"""Black-box v11 CLI tests: controlled inputs, live snapshots, exact old/new algorithm parity."""
import csv
import json
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1])
repo = pathlib.Path(__file__).resolve().parents[1]

def run(algorithm, live, output):
    p = subprocess.run([
        str(exe), '--geometries', 'square4', '--sizes', '5', '--thresholds', '5',
        '--trials', '2', '--additions', '6', '--seed', '12345',
        '--initial-csv', str(repo/'sample/controlled/v11/initial_full_5x5.csv'),
        '--sequence-csv', str(repo/'sample/controlled/v11/ordered_additions_5x5.csv'),
        '--output', str(output), '--output-mode', 'compact', '--algorithm', algorithm,
        '--live-analytics', '1' if live else '0', '--analytics-ms', '100',
    ], text=True, capture_output=True, check=True)
    hist_dir = output/'configuration_0001'/'combined_frequency'
    files = {f.name:f.read_bytes() for f in hist_dir.glob('*frequency.csv')}
    assert len(files)==5
    if live:
        updates=[json.loads(l.partition(' ')[2]) for l in p.stderr.splitlines() if l.startswith('SP_ANALYTICS ')]
        assert updates and updates[-1]['recorded']==12
        assert updates[-1]['geometry']=='square4' and updates[-1]['side']==5 and updates[-1]['threshold']==5
        assert dict(updates[-1]['histograms']['duration']) == {0:10,3:2}
    else:
        assert 'SP_ANALYTICS' not in p.stderr
    with (hist_dir/'duration_frequency.csv').open() as f:
        rows={int(r['duration']):int(r['frequency']) for r in csv.DictReader(f)}
    assert rows=={0:10,3:2}, rows
    return files

with tempfile.TemporaryDirectory() as tmp:
    root=pathlib.Path(tmp)
    active=run('active',True,root/'active')
    reference=run('reference',True,root/'reference')
    no_live=run('active',False,root/'no_live')
    assert active==reference==no_live, 'Live monitoring or engine choice changed results'
print('v11 controlled and live analytics regression: passed')
