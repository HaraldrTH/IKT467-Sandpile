import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from plot_focused import int_filter, groups_for, descriptor, curve, choose
from analyze_sandpile import Dataset
from types import SimpleNamespace

class FocusedTests(unittest.TestCase):
    def make(self,g,n,t,h=None):
        d=Dataset((g,n,t),f'{g}|N={n}|T={t}')
        d.hist['toppled_cells'].update(h or {0:2,1:3,2:5})
        d.additions=sum(d.hist['toppled_cells'].values())
        return d
    def test_ranges(self):
        self.assertEqual(int_filter('10:20:5,30'),{10,15,20,30})
    def test_offsets(self):
        d=self.make('square4',20,9)
        self.assertEqual(descriptor(d)['offset'],5)
    def test_geometry_comparison_groups_keep_size_and_offset(self):
        d=[self.make('square4',20,9),self.make('triangular6',20,11),self.make('square4',30,9)]
        groups=groups_for(d,'geometry',True)
        self.assertEqual(sorted(map(len,groups.values())),[1,2])
    def test_ccdf_denominator_includes_zero_events(self):
        d=self.make('square4',10,5)
        x,y=curve(d,'toppled_cells','ccdf')
        self.assertEqual(x.tolist(),[1,2]);self.assertAlmostEqual(y[0],.8);self.assertAlmostEqual(y[1],.5)
    def test_filter(self):
        d=[self.make('square4',20,5),self.make('square4',40,5),self.make('cubic6',20,7)]
        a=SimpleNamespace(geometries='square4',sizes='20',thresholds=None,threshold_offsets='1',dimension='both')
        self.assertEqual(len(choose(d,a)),1)

if __name__=='__main__':unittest.main()
