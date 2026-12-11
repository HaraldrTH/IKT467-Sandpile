"""Run from package root: python -m unittest discover -s tests -v"""
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from analyze_sandpile import load_runs,discover_batches,positive_bins,fit_tail,synthetic_tail,analyze_psd

class AnalysisTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.datasets,cls.notes=load_runs([ROOT/'examples/demo_v11_1_results'])
    def test_real_v11_histogram_sums(self):
        self.assertEqual(len(self.datasets),6)
        self.assertFalse(self.notes)
        for d in self.datasets:
            self.assertEqual(d.additions,3600)
            for m, hist in d.hist.items():
                self.assertEqual(sum(hist.values()),3600,(d.label,m))
    def test_recursive_discovery_and_overlapping_roots(self):
        from shutil import copytree
        with TemporaryDirectory() as tmp:
            parent=Path(tmp)/'results'
            example=ROOT/'examples/demo_v11_1_results'
            copytree(example,parent/'batch_a')
            copytree(example,parent/'nested'/'batch_b')
            batches=discover_batches([parent,parent/'batch_a'])
            self.assertEqual(len(batches),2)
            grouped,notes=load_runs(batches)
            self.assertEqual(len(grouped),6)
            self.assertTrue(all(d.additions==7200 for d in grouped))
            self.assertFalse(notes)

    def test_distance_key_conversion(self):
        d=self.datasets[0]
        keys,counts=positive_bins(d,'distance')
        self.assertTrue(np.all(keys>0))
        self.assertTrue(np.all(counts>0))
    def test_discrete_fit_and_sampler(self):
        rng=np.random.default_rng(42)
        x=synthetic_tail(2.4,5,2500,'integer',rng)
        values,counts=np.unique(x,return_counts=True)
        fit=fit_tail(values,counts,5,'integer')
        self.assertTrue(2.1<fit['alpha']<2.7,fit)
        self.assertTrue(fit['ks']<0.06,fit)
    def test_psd_example(self):
        with TemporaryDirectory() as tmp:
            result=analyze_psd(ROOT/'examples/synthetic_activity_1overf.csv',Path(tmp),1.0,0.01,0.2)
            self.assertTrue(0.65<result['beta']<1.35)
            self.assertTrue((Path(tmp)/'timeseries_psd.png').exists())

if __name__=='__main__':unittest.main()
