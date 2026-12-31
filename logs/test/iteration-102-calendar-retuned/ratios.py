"""Tables of the calendar tuned again, from rows.csv.gz. Geometric mean over the seeds, 95 % Student t, not adjusted.

    ratios.py     also compares the rows of v11 and of the published calendar with those of iterations 101 and 093
"""
import csv, gzip, json, math, statistics as st, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; LOGS = HERE.parent; sys.path[:0] = [str(LOGS.parents[1])]
from tools.experiments.stats import t_quantile
read = lambda p: list(csv.DictReader(gzip.open(p, 'rt')))
ROWS = read(HERE / 'rows.csv.gz'); R = {(r['cell'], r['arm'], r['seed']): float(r['age']) for r in ROWS}
CELLS = list(dict.fromkeys(k[0] for k in R)); SEEDS = sorted({k[2] for k in R})
def ratio(cells, a, b):
    v = [st.fmean(math.log(R[c, a, s] / R[c, b, s]) for c in cells) for s in SEEDS]
    m, h = st.fmean(v), t_quantile(.975, len(v) - 1) * st.stdev(v) / len(v) ** .5
    return '%.3f [%.3f, %.3f]' % tuple(map(math.exp, (m, m - h, m + h)))
PAIRS = (('v11', 'published'), ('v11', 'retuned'), ('v11_16ppm', 'retuned_16ppm'), ('retuned', 'published'))
if __name__ == '__main__':
    new = json.loads((HERE / 'settings.json').read_text()); mean = lambda c, a: st.fmean(R[c, a, s] for s in SEEDS)
    print('| Network | v11 / published | v11 / tuned again | the same, 16 ppm in both | tuned again / published | Ages, v11 / published / again | New setting |\n|---|---|---|---|---|---|---|')
    for c in CELLS: print('|', c, '|', ' | '.join(ratio([c], *p) for p in PAIRS), '|', ' / '.join('%.3f' % mean(c, a) for a in ('v11', 'published', 'retuned')), '|', ', '.join(map(str, new[c])), '|')
    for name, cells in (('64 Clients, 5', CELLS[:5]), ('128 Clients, 6', CELLS[5:]), ('all 11', CELLS)): print('|', name, '|', ' | '.join(ratio(cells, *p) for p in PAIRS), '| | |')
    old = {(r['cell'], 'v11', r['seed']): float(r['age']) for r in read(LOGS / 'iteration-101-basic-rows.csv.gz')}
    old |= {(r['cell'], 'published', r['seed']): float(r['age']) for r in read(LOGS / 'iteration-093-wire-v10-runs.csv.gz') if r['arm'] == 'dense'}
    for a in ('v11', 'published'): print(a, sum(old[c, a, s] == R[c, a, s] for c in CELLS for s in SEEDS), 'of', len(CELLS) * len(SEEDS), 'rows equal the archive')
