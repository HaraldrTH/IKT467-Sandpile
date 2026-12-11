#!/usr/bin/env python3
"""Post-process SandpileCore v11/v11.1 frequency exports; does not modify them."""
from __future__ import annotations
import argparse, csv, json, math, re, sys, warnings
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from scipy.optimize import minimize_scalar
from scipy.special import zeta as hurwitz_zeta
from scipy import stats, signal

METRICS = {
    'duration': ('duration_frequency.csv', 'duration', 'Avalanche duration (rounds)', 'integer'),
    'distance': ('distance_squared_x4_frequency.csv', 'distance_squared_x4', 'Maximum propagation distance', 'continuous'),
    'topplings': ('topplings_frequency.csv', 'topplings', 'Total topplings', 'integer'),
    'toppled_cells': ('toppled_cells_frequency.csv', 'toppled_cells', 'Distinct toppled cells (area/volume)', 'integer'),
    'peak_topples': ('peak_topples_frequency.csv', 'peak_simultaneous', 'Peak simultaneous topplings', 'integer'),
}
COLORS = plt.rcParams['axes.prop_cycle'].by_key()['color']

@dataclass
class Dataset:
    key: tuple
    label: str
    sources: list
    hist: dict
    provenance: set
    additions: int = 0
    def __init__(self, key, label):
        self.key, self.label = key, label
        self.sources, self.provenance = [], set()
        self.hist = {m: defaultdict(int) for m in METRICS}
        self.additions = 0

def read_hist(path: Path, expected_field: str):
    with path.open(newline='', encoding='utf-8-sig') as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames or expected_field not in reader.fieldnames or 'frequency' not in reader.fieldnames:
            raise ValueError(f'{path}: expected columns {expected_field},frequency; found {reader.fieldnames}')
        out = {}
        for row in reader:
            value = int(row[expected_field]); count = int(row['frequency'])
            if value < 0 or count < 0: raise ValueError(f'{path}: negative values or frequencies')
            if value in out: raise ValueError(f'{path}: duplicate measurement bin {value}')
            out[value] = count
        return out

def discover_batches(inputs):
    """Accept direct batch directories or parent folders containing batches recursively.

    Resolve and deduplicate paths so overlapping input roots never double-count a batch.
    A batch is identified by summary.csv plus configuration_*/combined_frequency.
    """
    found = set()
    for folder in inputs:
        root = Path(folder).expanduser().resolve()
        if not root.is_dir():
            raise FileNotFoundError(f'Input directory does not exist: {root}')
        candidates = [root] if (root / 'summary.csv').is_file() else root.rglob('summary.csv')
        for candidate in candidates:
            batch = root if candidate == root else candidate.parent
            if not (batch / 'summary.csv').is_file():
                continue
            if not any(batch.glob('configuration_*/combined_frequency')):
                continue
            found.add(batch.resolve())
    if not found:
        raise FileNotFoundError('No SandpileCore batches found. Expected batch_*/summary.csv and configuration_*/combined_frequency/ below the supplied directory.')
    return sorted(found)

def load_runs(inputs, grouping='lattice'):
    groups = {}; notes = []
    seen_roots=set()
    for folder in inputs:
        root = Path(folder).expanduser().resolve()
        if root in seen_roots: raise ValueError(f'Duplicate batch folder argument: {root} (would double-count observations)')
        seen_roots.add(root)
        if not (root/'summary.csv').is_file():
            raise FileNotFoundError(f'{root}/summary.csv missing: supply SandpileCore batch result folder(s), not a CSV directly')
        configs = defaultdict(list)
        with (root/'summary.csv').open(newline='', encoding='utf-8-sig') as f:
            for row in csv.DictReader(f):
                configs[int(row['config_id'])].append(row)
        for config_id, records in configs.items():
            geom = records[0]['geometry']; side = int(records[0]['side']); threshold = int(records[0]['threshold'])
            if any((r['geometry'], int(r['side']), int(r['threshold']))!=(geom,side,threshold) for r in records):
                raise ValueError(f'{root}: mismatched configuration rows for ID {config_id}')
            # Never combine final and checkpoint outputs: checkpoint values are already included in final.
            cdir = root / f'configuration_{config_id:04d}' / 'combined_frequency'
            if not cdir.is_dir():
                raise FileNotFoundError(f'No final combined_frequency folder at {cdir}')
            meta = {}
            if (cdir/'parameters.json').exists():
                meta = json.loads((cdir/'parameters.json').read_text(encoding='utf-8'))
            # Strict mode can retain differences that matter when testing stationarity.
            prov = (meta.get('initial_csv',''), meta.get('sequence_csv',''),
                    meta.get('initial_excess_min','?'), meta.get('initial_excess_max','?'),
                    meta.get('planned_additions_per_trial', records[0].get('planned_additions','?')))
            key = (geom,side,threshold) if grouping=='lattice' else (geom,side,threshold,*prov)
            if key not in groups:
                suffix = '' if grouping=='lattice' else f' | input={str(prov)[:36]}'
                groups[key] = Dataset(key, f'{geom} | N={side} | T={threshold}'+suffix)
            obj = groups[key]
            obj.sources.append(f'{root.name}/configuration_{config_id:04d}')
            obj.provenance.add(str(prov))
            completed = sum(int(r.get('completed_additions','0')) for r in records)
            obj.additions += completed
            for metric,(fname,field,_,_) in METRICS.items():
                path = cdir/fname
                if not path.exists(): continue  # metric can be intentionally unselected
                hist = read_hist(path,field)
                if completed and sum(hist.values())!=completed:
                    notes.append(f'WARNING {path}: histogram count={sum(hist.values())}, summary completed additions={completed}')
                for x,n in hist.items(): obj.hist[metric][x]+=n
    return list(groups.values()), notes

def positive_bins(d, metric):
    k=np.array(sorted(x for x,n in d.hist[metric].items() if x>0 and n>0),dtype=float)
    count=np.array([d.hist[metric][int(x)] for x in k],dtype=np.int64)
    if metric=='distance': k=np.sqrt(k)/2.0 # Exact SandpileCore frequency key encoding
    return k,count

def weighted_ks(x,c,alpha,xmin,kind):
    n=c.sum(); ecdf=np.cumsum(c)/n; before=(np.cumsum(c)-c)/n
    if kind=='integer':
        norm=hurwitz_zeta(alpha,xmin)
        mcdf=1-hurwitz_zeta(alpha,x+1)/norm
        mprev=1-hurwitz_zeta(alpha,x)/norm
    else:
        mcdf=1-(x/xmin)**(1-alpha)
        mprev=mcdf # No CDF jump at a single point for continuous observations
    return float(max(np.max(np.abs(ecdf-mcdf)),np.max(np.abs(before-mprev))))

def fit_tail(x,counts,xmin,kind):
    mask=x>=xmin; x=x[mask]; c=counts[mask]
    n=int(c.sum())
    if n<2 or np.unique(x).size<2: return None
    if kind=='integer':
        sumlog=float(c@np.log(x))
        def nll(a):
            if a<=1.000001: return np.inf
            return a*sumlog+n*np.log(hurwitz_zeta(a,xmin))
        res=minimize_scalar(nll,bounds=(1.00001,9.0),method='bounded',options={'xatol':1e-7})
        alpha=float(res.x)
        logp=-alpha*np.log(x)-np.log(hurwitz_zeta(alpha,xmin))
        meanexcess=float(c@(x-xmin))/n
        # Discrete exponential/geometric alternative on the SAME tail and cutoff
        q=n/(n+n*meanexcess) if meanexcess>0 else 1.-1e-12
        q=np.clip(q,1e-12,1-1e-12)
        logalt=np.log(q)+(x-xmin)*np.log1p(-q)
        alt_name='geometric'
    else:
        sumlog=float(c@np.log(x/xmin))
        if sumlog<=0: return None
        alpha=1+n/sumlog
        logp=np.log(alpha-1)-np.log(xmin)-alpha*np.log(x/xmin)
        meanexcess=float(c@(x-xmin))/n
        lam=1/max(meanexcess,1e-12)
        logalt=np.log(lam)-lam*(x-xmin)
        alt_name='exponential'
    ks=weighted_ks(x,c,alpha,xmin,kind)
    delta=logp-logalt
    llr=float(c@delta)
    mean_delta=llr/n
    var=float(c@((delta-mean_delta)**2)/n)
    z=math.sqrt(n)*mean_delta/math.sqrt(var) if var>1e-15 else float('nan')
    vuong_p=2*stats.norm.sf(abs(z)) if np.isfinite(z) else float('nan')
    return dict(xmin=float(xmin),alpha=float(alpha),ks=ks,tail_n=n,
                tail_fraction=n/int(counts.sum()), loglikelihood_ratio_vs_exp=float(llr),
                vuong_z=float(z),vuong_p=float(vuong_p),alternative=alt_name)

def select_fit(x,c,kind,min_tail,max_cutoffs):
    if len(x)<3 or c.sum()<min_tail: return None
    # reconstructed direct candidate list to ensure correct indexing
    valid_indices=np.where(np.cumsum(c[::-1])[::-1]>=min_tail)[0]
    valid_indices=valid_indices[valid_indices<len(x)-2]
    if len(valid_indices)>max_cutoffs:
        valid_indices=valid_indices[np.unique(np.linspace(0,len(valid_indices)-1,max_cutoffs,dtype=int))]
    fits=[fit_tail(x,c,float(x[i]),kind) for i in valid_indices]
    fits=[f for f in fits if f is not None]
    return min(fits,key=lambda f:f['ks']) if fits else None

def synthetic_tail(alpha,xmin,n,kind,rng):
    if kind=='continuous': return xmin*(1-rng.random(n))**(-1/(alpha-1))
    # Exact conditional discrete power-law samples by Hurwitz-zeta survival inversion.
    # S(k)=P(X>=k)=zeta(alpha,k)/zeta(alpha,xmin).
    target=rng.random(n)
    norm=hurwitz_zeta(alpha,xmin)
    lo=np.full(n,int(xmin),dtype=np.int64)
    hi=np.full(n,int(xmin)+1,dtype=np.int64)
    # Invert S(X) > target using exponential bracket.
    for _ in range(58):
        surv=hurwitz_zeta(alpha,hi.astype(float))/norm
        need=surv>target
        if not need.any(): break
        hi[need]=np.minimum(hi[need]*2,np.iinfo(np.int64).max//2)
    for _ in range(60):
        mask=hi-lo>1
        if not mask.any(): break
        mid=lo+(hi-lo)//2
        surv=hurwitz_zeta(alpha,mid.astype(float))/norm
        move=mask&(surv>target)
        lo[move]=mid[move]
        hi[mask&~move]=mid[mask&~move]
    return lo.astype(float)

def bootstrap_p(x,c,fit,kind,reps,rng):
    """Conditional tail bootstrap with fixed xmin and refitted alpha.
    NOT the full cutoff-reselection semiparametric Clauset test.
    """
    if reps<=0: return float('nan')
    xmin=fit['xmin']; n=fit['tail_n']; observed=fit['ks']; surpass=0
    for _ in range(reps):
        vals=synthetic_tail(fit['alpha'],xmin,n,kind,rng)
        v,cc=np.unique(vals,return_counts=True)
        est=fit_tail(v,cc,xmin,kind)
        if est is not None and est['ks']>=observed: surpass+=1
    return (surpass+1)/(reps+1)

def write_table(path,rows,columns):
    with path.open('w',newline='',encoding='utf-8') as f:
        wr=csv.DictWriter(f,fieldnames=columns,extrasaction='ignore'); wr.writeheader(); wr.writerows(rows)

def plot_metric(datasets,metric,fit_lookup,outdir,mode='probability',show_fit=True):
    fig,ax=plt.subplots(figsize=(9,6))
    plotted=False
    for i,d in enumerate(datasets):
        x,c=positive_bins(d,metric)
        if not len(x): continue
        y=c.astype(float)/(sum(d.hist[metric].values()) if mode=='probability' else 1)
        color=COLORS[i%len(COLORS)]; ax.scatter(x,y,s=13,alpha=.7,label=d.label,color=color)
        fit=fit_lookup.get((d.key,metric))
        if show_fit and fit and np.isfinite(fit['alpha']):
            xmin=fit['xmin']; tail=x>=xmin
            if tail.any():
                xx=np.geomspace(xmin,max(x.max(),xmin*1.01),120)
                if metric=='distance':
                    # Density and observed irregular discrete mass bins have incompatible units;
                    # do not overlay an uncalibrated continuous density on point frequencies.
                    pass
                else:
                    yy=xx**(-fit['alpha'])/hurwitz_zeta(fit['alpha'],xmin)
                    yy=yy*(fit['tail_n']/max(sum(d.hist[metric].values()),1))
                    if mode=='count': yy=yy*sum(d.hist[metric].values())
                    ax.plot(xx,yy,'--',lw=1.6,color=color,alpha=.9)
        plotted=True
    if plotted:
        ax.set(xscale='log',yscale='log',xlabel=METRICS[metric][2],ylabel=('Proportion of additions' if mode=='probability' else 'Number of occurrences'),title=f'{metric}: combined distributions by lattice configuration')
        ax.legend(fontsize=7,loc='best'); ax.grid(True,which='both',alpha=.18)
        ax.text(.01,.01,'Zero-valued observations and zero-frequency bins excluded from log axes',transform=ax.transAxes,fontsize=7,alpha=.75)
        fig.tight_layout();fig.savefig(outdir/f'compare_{metric}.png',dpi=160)
    plt.close(fig)

def plot_scatter(rows,metric_x,metric_y,outdir):
    by={}
    for row in rows:
        if row['metric'] in (metric_x,metric_y) and row['mean_all_additions']!='':
            by.setdefault(row['config_key'],{})[row['metric']]=row
    fig,ax=plt.subplots(figsize=(8,6)); plotted=False
    for k,rr in by.items():
        if len(rr)<2:continue
        ax.scatter(float(rr[metric_x]['mean_all_additions']),float(rr[metric_y]['mean_all_additions']),s=45)
        ax.annotate(rr[metric_x]['label'],(float(rr[metric_x]['mean_all_additions']),float(rr[metric_y]['mean_all_additions'])),fontsize=7,xytext=(4,4),textcoords='offset points')
        plotted=True
    if plotted:
        ax.set(xlabel=f'Mean {metric_x}',ylabel=f'Mean {metric_y}',title='Comparison of aggregate means by configuration')
        ax.grid(alpha=.2);fig.tight_layout();fig.savefig(outdir/f'mean_{metric_x}_vs_{metric_y}.png',dpi=160)
    plt.close(fig)

def analyze_psd(csvpath,outdir,dt,fmin,fmax,output_name='timeseries_psd.png'):
    with Path(csvpath).open(newline='',encoding='utf-8-sig') as f:
        rows=list(csv.DictReader(f))
    if not rows or 'activity' not in rows[0]:
        raise ValueError('Time series needs activity column and one ordered sample per row (optional step column)')
    activity=np.array([float(r['activity']) for r in rows])
    if len(activity)<64 or not np.isfinite(activity).all():
        raise ValueError('Time series must contain at least 64 finite ordered activity values')
    if 'step' in rows[0]:
        steps=np.array([float(r['step']) for r in rows]); dif=np.diff(steps)
        if not np.allclose(dif,dif[0]) or dif[0]<=0:
            raise ValueError('Time-series steps must be evenly spaced')
        dt=dt*float(dif[0])
    if np.std(activity)==0: raise ValueError('Activity series is constant; PSD slope not identifiable')
    fs=1/dt
    nperseg=min(1024,len(activity)//2)
    freq,psd=signal.welch(activity,fs=fs,nperseg=nperseg,detrend='linear',scaling='density')
    mask=(freq>0)&(psd>0)&np.isfinite(psd)
    if fmin is not None:mask&=freq>=fmin
    if fmax is not None:mask&=freq<=fmax
    if mask.sum()<8: raise ValueError('Fewer than 8 positive PSD bins in selected frequency band')
    logf=np.log(freq[mask]); logp=np.log(psd[mask]); slope,intercept,r,p,stderr=stats.linregress(logf,logp)
    beta=-float(slope)
    fig,ax=plt.subplots(figsize=(8,6));ax.loglog(freq[freq>0],psd[freq>0],alpha=.6,label='Welch PSD')
    xx=np.geomspace(freq[mask].min(),freq[mask].max(),120)
    ax.loglog(xx,np.exp(intercept)*xx**slope,'--',label=f'Band fit: beta={beta:.3f}')
    ax.set(xlabel='Frequency (inverse model time units)',ylabel='Power spectral density',title='Time-series spectral analysis (not derivable from histograms)')
    ax.legend();ax.grid(True,which='both',alpha=.2);fig.tight_layout();fig.savefig(outdir/output_name,dpi=160);plt.close(fig)
    return dict(beta=beta,beta_distance_to_1=abs(beta-1),regression_r2=float(r*r),slope_se=float(stderr),
                frequency_min=float(freq[mask].min()),frequency_max=float(freq[mask].max()),time_samples=len(activity),
                warning='PSD slope is descriptive; not sufficient evidence of 1/f behavior or SOC.')

def main(argv=None):
    p=argparse.ArgumentParser(description='SandpileCore v11.1 frequency analysis (separate from optional temporal PSD)')
    p.add_argument('runs',nargs='*',help='Batch folders or a parent results folder; nested batches are discovered recursively')
    p.add_argument('--output','-o',default='sandpile_analysis')
    p.add_argument('--grouping',choices=('lattice','strict'),default='lattice')
    p.add_argument('--mode',choices=('count','probability'),default='probability')
    p.add_argument('--min-tail',type=int,default=40,help='Minimum observations in fitted tail')
    p.add_argument('--max-cutoffs',type=int,default=24,help='Number of candidate xmin values')
    p.add_argument('--bootstrap',type=int,default=30,help='Conditional fixed-cutoff KS bootstrap repetitions (0 disables)')
    p.add_argument('--seed',type=int,default=2026)
    p.add_argument('--target-alpha',type=float,default=None,help='Optional descriptive exponent target; NOT a 1/f criterion')
    p.add_argument('--timeseries',action='append',default=[],help='Optional ordered CSV of step,activity for separate PSD analysis; may repeat')
    p.add_argument('--sample-interval',type=float,default=1.0)
    p.add_argument('--fmin',type=float); p.add_argument('--fmax',type=float)
    args=p.parse_args(argv)
    if not args.runs and not args.timeseries:p.error('Supply output folder(s) and/or --timeseries CSV')
    if args.min_tail<5 or args.max_cutoffs<1 or args.bootstrap<0 or args.sample_interval<=0:p.error('Invalid fitting parameters')
    out=Path(args.output);out.mkdir(parents=True,exist_ok=True)
    rng=np.random.default_rng(args.seed)
    batch_paths=discover_batches(args.runs) if args.runs else []
    if batch_paths: print(f'Found {len(batch_paths)} unique batch folder(s) across the supplied input paths')
    datasets,notes=load_runs(batch_paths,args.grouping) if batch_paths else ([],[])
    metrics_rows=[];fit_lookup={};fixed_rows=[]
    for d in datasets:
        for metric in METRICS:
            hist=d.hist[metric]
            if not hist:continue
            total=int(sum(hist.values())); zcount=int(hist.get(0,0))
            positive_n=total-zcount
            x,c=positive_bins(d,metric)
            mean=float(np.sum(x*c)/total) if total else float('nan')
            row={'config_key':str(d.key),'label':d.label,'geometry':d.key[0], 'side':d.key[1], 'threshold':d.key[2],
                 'metric':metric,'observations':total,'nonzero_observations':positive_n,'zero_observations':zcount,
                 'zero_fraction':zcount/total if total else float('nan'),
                 'mean_all_additions':mean if total else '',
                 'min_positive':float(x.min()) if len(x) else '', 'max_positive':float(x.max()) if len(x) else '',
                 'xmin':'','alpha':'','ks':'','tail_n':'','tail_fraction':'','p_ks_fixed_xmin':'',
                 'loglikelihood_ratio_vs_exp':'','vuong_z':'','vuong_p':'','alternative':'',
                 'alpha_abs_difference_from_target':'','status':'insufficient data'}
            if total!=d.additions:
                notes.append(f'WARNING {d.label}/{metric}: bins total {total}, summary additions {d.additions}')
            if len(x):
                # Same positive-value cutoff across configurations, for a more transparent
                # (still imperfect) like-for-like tail diagnostic.
                common_xmin=1.0
                common_fit=fit_tail(x,c,common_xmin,METRICS[metric][3]) if int(c.sum())>=args.min_tail else None
                if common_fit:
                    fixed_rows.append(dict(config_key=str(d.key),label=d.label,metric=metric,
                        cutoff=common_xmin,alpha=common_fit['alpha'],ks=common_fit['ks'],
                        tail_n=common_fit['tail_n'],tail_fraction=common_fit['tail_fraction'],
                        loglikelihood_ratio_vs_exp=common_fit['loglikelihood_ratio_vs_exp'],
                        vuong_p=common_fit['vuong_p']))
                fit=select_fit(x,c,METRICS[metric][3],args.min_tail,args.max_cutoffs)
                if fit:
                    fit['p_ks_fixed_xmin']=bootstrap_p(x,c,fit,METRICS[metric][3],args.bootstrap,rng)
                    fit_lookup[(d.key,metric)]=fit
                    row.update(fit)
                    row['status']='tentative tail fit (continuous distance approximation)' if metric=='distance' else 'tentative discrete tail fit'
                    if args.target_alpha is not None: row['alpha_abs_difference_from_target']=abs(fit['alpha']-args.target_alpha)
            metrics_rows.append(row)
    if metrics_rows:
        cols=list(metrics_rows[0].keys());write_table(out/'fit_results.csv',metrics_rows,cols)
        if fixed_rows:write_table(out/'fixed_cutoff_comparison.csv',fixed_rows,list(fixed_rows[0]))
        for metric in METRICS:plot_metric(datasets,metric,fit_lookup,out,args.mode)
        for a,b in [('duration','topplings'),('toppled_cells','distance'),('toppled_cells','duration')]:
            plot_scatter(metrics_rows,a,b,out)
        write_table(out/'configuration_sources.csv',[dict(config_key=str(d.key),label=d.label,source=' | '.join(d.sources),provenance=' | '.join(sorted(d.provenance)),completed_additions=d.additions) for d in datasets],['config_key','label','source','provenance','completed_additions'])
    psd=None
    if args.timeseries:
        psd={};psd_rows=[]
        for i,source in enumerate(args.timeseries):
            name='timeseries_psd.png' if len(args.timeseries)==1 else f'timeseries_psd_{i+1:02d}.png'
            result=analyze_psd(source,out,args.sample_interval,args.fmin,args.fmax,output_name=name)
            psd[str(Path(source).resolve())]=result
            psd_rows.append({'source':str(source),'plot':name,**result})
        write_table(out/'psd_comparison.csv',psd_rows,list(psd_rows[0]))
        (out/'psd_result.json').write_text(json.dumps(psd,indent=2),encoding='utf-8')
    report=[
      '# SandpileCore results analysis', '',
      f'Batch folders discovered: {len(batch_paths)}. Configurations analyzed: {len(datasets)}. Results use grouping `{args.grouping}`.',
      '', '## What the fits mean',
      '* `alpha`: maximum-likelihood exponent of a fitted upper tail. NOT a measured temporal 1/f exponent.',
      '* `xmin`: lowest value included in that tail; searched by minimizing KS distance on a limited candidate grid.',
      '* `ks`: smaller values mean a smaller empirical-vs-fitted CDF discrepancy, but a small KS alone is not evidence of a power law.',
      '* `p_ks_fixed_xmin`: approximate conditional parametric bootstrap with fitted cutoff HELD FIXED and exponent refitted. This is NOT the full Clauset semiparametric bootstrap; do not treat p>0.1 as proof or p<0.1 as a definitive rejection.',
      '* `loglikelihood_ratio_vs_exp`: positive favors power-law tail, negative favors discrete geometric / continuous exponential tail; `vuong_p` is an approximate two-sided asymptotic diagnostic.',
      '* Different fitted `xmin` and tail fractions mean comparing KS/exponents across configurations is NOT a universal ranking of criticality.',
      '* `fixed_cutoff_comparison.csv` applies the same xmin=1 positive cutoff for transparent comparisons; this often fits poorly at low values and is NOT a definitive power-law validation. Use alongside auto-cutoff fits and finite-size checks.',
      '* Zero measurement values are included in all total counts and means; excluded only from logarithmic plotting and positive-tail fitting.',
      '* `distance`: keys are decoded as sqrt(distance_squared_x4)/2. Its continuous Pareto fit is approximate because geometric distances are discrete/irregular.',
      '* `toppled_cells` is closest to the 1987 paper\'s affected-sites cluster size. `topplings` counts repeated topplings and is NOT the same statistic.',
      '* Source experiments with different initialization or trial lengths are combined in `lattice` grouping; use `--grouping strict` to assess sensitivity to these choices.',
      '* The 1987 paper compares cluster size distributions and discusses 1/f spectra separately. A frequency histogram of avalanche magnitudes CANNOT supply a temporal power spectrum.',
      '* To assess an actual temporal 1/f claim, collect an ordered, evenly spaced activity series from a defined clock and pass `--timeseries`. PSD beta near one is descriptive, not sufficient proof.',
      '* Finite-size cutoffs and correlations between additions may invalidate independent-sample uncertainty assumptions. Compare matched experimental protocols and several sizes.',
      '', '## Diagnostics', *((['- '+n for n in notes]) if notes else ['No histogram-count mismatches reported.']),
      '', '## PSD', json.dumps(psd,indent=2) if psd else 'Not computed: no ordered activity time series supplied.',
    ]
    (out/'analysis_report.md').write_text('\n'.join(report)+'\n',encoding='utf-8')
    print(f'Analyzed {len(datasets)} configurations; outputs: {out.resolve()}')
    if notes:
        for n in notes: print(n,file=sys.stderr)
    return 0

if __name__=='__main__':raise SystemExit(main())
