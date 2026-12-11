#!/usr/bin/env python3
"""Focused, publication-style SandpileCore comparisons from original frequency exports.

Uses the existing verified recursive batch discovery and frequency loader in analyze_sandpile.py.
Does not rerun the potentially expensive power-law bootstrap; optional fit-result CSV
is used only for descriptive summary figures.
"""
from __future__ import annotations
import argparse
import csv
import math
import re
from collections import defaultdict
from pathlib import Path

import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.ticker import LogLocator, NullFormatter
from analyze_sandpile import METRICS, discover_batches, load_runs, positive_bins, write_table

DEGREE = {'square4':4,'square8':8,'triangular6':6,'cubic6':6,'fcc12':12,'cubic26':26}
DIM = {k: ('2D' if k in ('square4','square8','triangular6') else '3D') for k in DEGREE}
PALETTE = plt.get_cmap('tab10')


def int_filter(s):
    if not s: return None
    out=set()
    for item in s.split(','):
        item=item.strip()
        if not item: continue
        if ':' in item:
            bits=[int(v) for v in item.split(':')]
            if len(bits)!=3 or bits[2]<=0 or bits[1]<bits[0]:
                raise ValueError(f'Invalid range {item!r}: use start:end:step with positive step')
            out.update(range(bits[0],bits[1]+1,bits[2]))
        else: out.add(int(item))
    return out


def metric_list(s):
    wanted=[v.strip() for v in s.split(',') if v.strip()]
    unknown=set(wanted)-set(METRICS)
    if unknown: raise ValueError(f'Unknown metrics: {sorted(unknown)}; allowed: {list(METRICS)}')
    return list(dict.fromkeys(wanted))


def descriptor(d):
    g,n,t=d.key[:3]
    return dict(geometry=g,side=int(n),threshold=int(t),offset=int(t)-DEGREE[g],dimension=DIM[g])


def choose(datasets,args):
    geoms=set(v.strip() for v in args.geometries.split(',') if v.strip()) if args.geometries else None
    if geoms and geoms-set(DEGREE):raise ValueError(f'Unknown geometry {sorted(geoms-set(DEGREE))}')
    sizes=int_filter(args.sizes); thresholds=int_filter(args.thresholds); offsets=int_filter(args.threshold_offsets)
    result=[]
    for d in datasets:
        p=descriptor(d)
        if geoms is not None and p['geometry'] not in geoms: continue
        if sizes is not None and p['side'] not in sizes:continue
        if thresholds is not None and p['threshold'] not in thresholds:continue
        if offsets is not None and p['offset'] not in offsets:continue
        if args.dimension != 'both' and p['dimension']!=args.dimension:continue
        result.append(d)
    return sorted(result,key=lambda d:(descriptor(d)['dimension'],descriptor(d)['side'],descriptor(d)['offset'],descriptor(d)['geometry'],descriptor(d)['threshold']))


def groups_for(datasets,compare,split_dimensions):
    """Each plot changes only the compare variable; other axes held fixed.

    Group by geometry -> keep side and relative threshold offset fixed;
    by side -> keep geometry and offset fixed;
    by offset -> keep geometry and side fixed.
    """
    groups=defaultdict(list)
    for d in datasets:
        p=descriptor(d)
        if compare=='geometry':
            key=(('dimension',p['dimension']) if split_dimensions else ('dimension','mixed'),('side',p['side']),('offset',p['offset']))
        elif compare=='size': key=(('geometry',p['geometry']),('offset',p['offset']))
        else:key=(('geometry',p['geometry']),('side',p['side']))
        groups[key].append(d)
    return dict(sorted(groups.items(),key=lambda kv: str(kv[0])))


def curve(d,metric,style):
    x,c=positive_bins(d,metric)
    if not len(x):return x,x
    total=sum(d.hist[metric].values()) # includes zero-valued observations
    if style=='ccdf': y=np.cumsum(c[::-1],dtype=float)[::-1]/total
    elif style=='pmf': y=c.astype(float)/total
    else: raise ValueError(style)
    valid=(x>0)&(y>0)&np.isfinite(x)&np.isfinite(y)
    return x[valid],y[valid]


def var_label(d,compare):
    p=descriptor(d)
    if compare=='geometry': return f"{p['geometry']} (z={DEGREE[p['geometry']]})"
    if compare=='size': return f"N={p['side']}"
    return f"offset +{p['offset']} (T={p['threshold']})"


def plot_one(ax,ds,metric,compare,style,max_curves,show_points):
    # Chunk up comparisons so the legend never contains too many lines.
    for j,d in enumerate(ds):
        x,y=curve(d,metric,style)
        if len(x)==0: continue
        kw={'lw':1.7,'label':var_label(d,compare),'color':PALETTE(j%10)}
        if show_points:ax.loglog(x,y,marker='.',markersize=3.0,**kw)
        else:ax.loglog(x,y,**kw)
    ax.set(xlabel=METRICS[metric][2],ylabel='P(X ≥ x)' if style=='ccdf' else 'P(X = x)')
    ax.grid(True,which='major',alpha=.25);ax.grid(True,which='minor',alpha=.1)
    ax.legend(loc='best',fontsize=8,frameon=False)
    ax.xaxis.set_minor_locator(LogLocator(subs='auto'))
    ax.yaxis.set_minor_locator(LogLocator(subs='auto'))


def slug(k):
    return re.sub(r'[^a-zA-Z0-9_-]+','_', '_'.join(str(v) for x,v in k)).strip('_')


def make_comparisons(datasets,metrics,args,out):
    paths=[];manifest=[]
    grouped=groups_for(datasets,args.compare,args.split_dimensions)
    for metric in metrics:
        for key,ds in grouped.items():
            nonempty=[d for d in ds if sum(d.hist[metric].values())>0]
            if not nonempty:continue
            # Multiple experiments using strict provenance might share the same compare label;
            # plot them individually, but identify this in the manifest.
            for offset in range(0,len(nonempty),args.max_curves):
                subset=nonempty[offset:offset+args.max_curves]
                fig,ax=plt.subplots(figsize=(8.1,5.6))
                plot_one(ax,subset,metric,args.compare,args.plot_style,args.max_curves,args.points)
                fixed=', '.join(f'{name}={value}' for name,value in key)
                title=f'{METRICS[metric][2]} | varying {args.compare}\n{fixed}'
                ax.set_title(title,fontsize=11)
                fig.text(.02,.01,'Per-addition probabilities; zeros retained in totals but not shown on log axes.\n'
                    'Each curve is a separate lattice configuration. CCDFs show probability of ≥ the x value.',fontsize=7.3)
                fig.tight_layout(rect=(0,.065,1,1))
                name=f'{metric}_{args.compare}_{slug(key)}_part{1+offset//args.max_curves:02}.png'
                path=out/name;fig.savefig(path,dpi=args.dpi);plt.close(fig);paths.append(path)
                manifest.append(dict(file=name,metric=metric,compare=args.compare,fixed=fixed,
                                     curves=len(subset),sources=' | '.join(str(d.key) for d in subset)))
    if manifest:write_table(out/'plot_manifest.csv',manifest,list(manifest[0]))
    return paths,manifest


def make_facets(datasets,metrics,args,out):
    groups=groups_for(datasets,args.compare,args.split_dimensions)
    paths=[]
    # Each page contains a maximum of 6 groups, each with max_curves lines.
    for metric in metrics:
        items=[(k,v) for k,v in groups.items() if any(sum(d.hist[metric].values()) for d in v)]
        if not items:continue
        for pgstart in range(0,len(items),6):
            chunk=items[pgstart:pgstart+6]
            fig,axes=plt.subplots(2,3,figsize=(14,8.6),squeeze=False)
            all_x=[]; all_y=[]
            for i,(key,ds) in enumerate(chunk):
                ax=axes.flat[i]
                subset=ds[:args.max_curves]
                plot_one(ax,subset,metric,args.compare,args.plot_style,args.max_curves,args.points)
                ax.set_title(', '.join(f'{n}={v}' for n,v in key),fontsize=9)
                for d in subset:
                    x,y=curve(d,metric,args.plot_style)
                    if len(x):all_x.extend([x.min(),x.max()]); all_y.extend([y.min(),y.max()])
            for i in range(len(chunk),6):axes.flat[i].set_visible(False)
            if all_x and all_y:
                for i in range(len(chunk)):
                    axes.flat[i].set(xlim=(max(min(all_x)*.8,1e-8),max(all_x)*1.3),
                                     ylim=(max(min(all_y)*.6,1e-10),min(1.,max(all_y)*1.5)))
            fig.suptitle(f'{METRICS[metric][2]} — small multiples (varying {args.compare})',fontsize=13)
            fig.text(.02,.012,'Same axis bounds within this page. Other parameters held fixed in each panel. '
                'Zero-valued measurements remain in normalization.',fontsize=8)
            fig.tight_layout(rect=(0,.035,1,.96))
            name=f'facets_{metric}_{args.compare}_page{1+pgstart//6:02}.png'
            path=out/name;fig.savefig(path,dpi=args.dpi);plt.close(fig);paths.append(path)
    return paths


def read_fit_table(path):
    if path is None:return []
    if not path.is_file():raise FileNotFoundError(f'Missing fit-results CSV: {path}')
    with path.open(newline='',encoding='utf-8-sig') as f:return list(csv.DictReader(f))


def make_fit_summaries(fits,datasets,metrics,args,out):
    """Optional descriptive summaries from existing full-tool fit_results.csv.
    Fitted xmin differs by configuration; these are *not* objective SOC rankings.
    """
    if not fits:return []
    selected={(d.key[0],int(d.key[1]),int(d.key[2])) for d in datasets}
    allowed=[]
    for r in fits:
        try:
            key=(r['geometry'],int(r['side']),int(r['threshold']))
            if key not in selected or r['metric'] not in metrics:continue
            if r.get('status')=='insufficient data' or not r.get('alpha') or not r.get('ks'):continue
            if not all(math.isfinite(float(r[n])) for n in ('alpha','ks','xmin')):continue
            allowed.append({**r,'side_num':key[1],'offset_num':key[2]-DEGREE[key[0]]})
        except (KeyError,ValueError,TypeError):continue
    paths=[]
    for metric in metrics:
        rows=[r for r in allowed if r['metric']==metric]
        if not rows:continue
        # Exponent-versus-size; compare only within matching neighbor-relative threshold offsets.
        offsets=sorted(set(r['offset_num'] for r in rows))
        for off in offsets:
            subset=[r for r in rows if r['offset_num']==off]
            geomsets=sorted(set(r['geometry'] for r in subset))
            fig,ax=plt.subplots(figsize=(8,5.5));plotted=False
            for i,g in enumerate(geomsets):
                pairs=sorted((r['side_num'],float(r['alpha'])) for r in subset if r['geometry']==g)
                if not pairs:continue
                xx,yy=zip(*pairs)
                ax.plot(xx,yy,marker='o',lw=1.8,label=g,color=PALETTE(i%10));plotted=True
            if plotted:
                ax.set(xlabel='Lattice side length N',ylabel='Fitted tail exponent α',
                       title=f'{metric}: estimated exponent vs lattice size | threshold = neighbors + {off}')
                ax.grid(alpha=.2);ax.legend(fontsize=8)
                fig.text(.02,.015,'Exploratory: each fitted tail may have a different xmin; not a ranking of SOC.',fontsize=8)
                fig.tight_layout(rect=(0,.045,1,1)); path=out/f'alpha_vs_size_{metric}_offset{off}.png';fig.savefig(path,dpi=args.dpi);paths.append(path)
            plt.close(fig)
        # Heatmaps only at fixed side lengths; label alpha and KS separately.
        sides=sorted(set(r['side_num'] for r in rows))
        for n in sides:
            part=[r for r in rows if r['side_num']==n]
            geoms=sorted(set(r['geometry'] for r in part));offs=sorted(set(r['offset_num'] for r in part))
            if len(geoms)<2 and len(offs)<2:continue
            for stat in ('alpha','ks'):
                arr=np.full((len(geoms),len(offs)),np.nan)
                for r in part:arr[geoms.index(r['geometry']),offs.index(r['offset_num'])]=float(r[stat])
                fig,ax=plt.subplots(figsize=(max(5,1.5*len(offs)+2.2),max(3.3,.6*len(geoms)+1.9)))
                palette=plt.get_cmap('viridis').copy();palette.set_bad('#eeeeee')
                m=ax.imshow(np.ma.masked_invalid(arr),aspect='auto',cmap=palette)
                ax.set_xticks(range(len(offs)),[f'+{v}' for v in offs]);ax.set_yticks(range(len(geoms)),geoms)
                ax.set(xlabel='Threshold offset from neighbor count',ylabel='Geometry',
                       title=f'{metric} | side={n} | {stat.upper()} (fitted tails)')
                for i in range(len(geoms)):
                    for j in range(len(offs)):
                        if np.isfinite(arr[i,j]):ax.text(j,i,f'{arr[i,j]:.3f}',ha='center',va='center',color='white' if m.norm(arr[i,j])<.65 else 'black',fontsize=8)
                fig.colorbar(m,ax=ax,label=('Exponent α' if stat=='alpha' else 'KS discrepancy'))
                fig.text(.02,.01,'Different xmin/tail sizes may limit direct comparison. Blank = no fitted data.',fontsize=7)
                fig.tight_layout(rect=(0,.045,1,1))
                path=out/f'heatmap_{stat}_{metric}_side{n}.png';fig.savefig(path,dpi=args.dpi);paths.append(path);plt.close(fig)
    return paths


def main(argv=None):
    p=argparse.ArgumentParser(description='Focused comparison figures from SandpileCore batch results (uses original frequency tables)')
    p.add_argument('results',nargs='+',help='One or more batch folders or recursively scanned top-level results folders')
    p.add_argument('--output','-o',default='focused_plots')
    p.add_argument('--geometries',help='Comma-separated e.g. square4,square8,triangular6')
    p.add_argument('--sizes',help='Comma-separated values and inclusive start:end:step ranges, e.g. 20,40,60 or 20:80:20')
    p.add_argument('--thresholds',help='Filter effective absolute thresholds')
    p.add_argument('--threshold-offsets',help='Filter effective threshold minus nominal neighbor count, e.g. 1,3,5')
    p.add_argument('--metrics',default=','.join(METRICS),help='Comma-separated measurement names')
    p.add_argument('--dimension',choices=('2D','3D','both'),default='both')
    p.add_argument('--compare',choices=('geometry','size','offset'),default='geometry',help='Variable to change within each graph')
    p.add_argument('--plot-style',choices=('ccdf','pmf'),default='ccdf',help='CCDF (default) or raw-bin probability mass')
    p.add_argument('--grouping',choices=('lattice','strict'),default='lattice',help='Aggregation across differing trial procedures')
    p.add_argument('--max-curves',type=int,default=4)
    p.add_argument('--dpi',type=int,default=180)
    p.add_argument('--points',action='store_true',help='Show every measured bin as a marker')
    p.add_argument('--small-multiples',action='store_true',help='Generate 2x3 panels with common axes')
    p.add_argument('--mix-dimensions',action='store_true',help='When comparing geometry, allow 2D and 3D curves on the same axes')
    p.add_argument('--fit-results',type=Path,help='Optional prior full-analysis fit_results.csv for alpha-vs-size and heatmaps; does NOT rerun fits')
    args=p.parse_args(argv)
    if args.max_curves<1 or args.dpi<60:p.error('max-curves must be positive; dpi >= 60')
    try:
        metrics=metric_list(args.metrics)
        batches=discover_batches(args.results)
        datasets,notes=load_runs(batches,args.grouping)
        chosen=choose(datasets,args)
        if not chosen:raise ValueError('No configurations matched your filters; inspect the available geometries, sizes and offsets')
        args.split_dimensions=not args.mix_dimensions
        out=Path(args.output).expanduser();out.mkdir(parents=True,exist_ok=True)
        files,manifest=make_comparisons(chosen,metrics,args,out)
        facets=make_facets(chosen,metrics,args,out) if args.small_multiples else []
        summaries=make_fit_summaries(read_fit_table(args.fit_results),chosen,metrics,args,out)
        rows=[]
        for d in chosen:
            pdesc=descriptor(d)
            for metric in metrics:
                n=sum(d.hist[metric].values())
                if not n:continue
                rows.append({**pdesc,'metric':metric,'observations':n,'zero_observations':d.hist[metric].get(0,0),
                             'sources':' | '.join(d.sources),'provenance':' | '.join(sorted(d.provenance))})
        if rows:write_table(out/'selected_configurations.csv',rows,list(rows[0]))
        report=['# Focused SandpileCore figures','',f'Loaded {len(batches)} batch directories and selected {len(chosen)} grouped configurations.',
                f'Grouping: {args.grouping}; comparison variable: {args.compare}; plot style: {args.plot_style}.',
                f'Created {len(files)} focused comparisons, {len(facets)} faceted figures, and {len(summaries)} fit summaries.',
                '', '## Interpretation and safeguards',
                '- Histograms are accumulated by the loader; charts show one line per configuration, NOT a line per avalanche.',
                '- CCDF: P(X >= x) = sum of frequencies >= x divided by ALL observed additions, including zero-valued events.',
                '- Log-log axes cannot draw measurement x=0. These observations remain in denominators and in selected_configurations.csv.',
                '- Each comparison varies one configuration variable while holding others fixed. 2D/3D are separated by default for geometry comparisons.',
                '- A fixed side length does NOT mean an equal number of sites across dimensions (N^2 vs N^3).',
                '- Results merged from different trial structures may not sample the same statistical regime. Use --grouping strict as a sensitivity check.',
                '- Optional fitted alpha/KS summaries come from the prior analysis and may use different xmin cutoffs. They are exploratory, not SOC scores.',
                '- Neither avalanche distributions nor these curves establish a temporal 1/f spectrum.',
                '', '## Source warnings',*(('- '+n for n in notes) if notes else ('No loader warnings.',))]
        (out/'focused_report.md').write_text('\n'.join(report)+'\n',encoding='utf-8')
        print(f'Batches={len(batches)}  selected configurations={len(chosen)}  plots={len(files)+len(facets)+len(summaries)}')
        print(f'Output: {out.resolve()}')
        return 0
    except (ValueError,FileNotFoundError) as e:
        p.error(str(e))

if __name__=='__main__':raise SystemExit(main())
