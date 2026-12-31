"""Tables of the span length test from the archived rows, geometric mean, 95 % Student t over the seeds.

    ratios.py         age of each arm against v11, and the best fixed lengths
    ratios.py all     also each network
"""
import csv, gzip, json, math, statistics as st, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; sys.path[:0] = [str(HERE), str(HERE.parents[2])]
from tools.experiments.stats import t_quantile
from run import ARMS, FIXED, GROUPS
def load(name): return {(r['group'], r['cell'], r['arm'], int(r['seed'])): r for r in csv.DictReader(gzip.open(HERE / name, 'rt'))}
R, T = load('rows.csv.gz'), load('tuning.csv.gz')
SEEDS, TUNING = sorted({k[3] for k in R}), sorted({k[3] for k in T})
def score(g, cells, a): return st.fmean(math.log(float(T[g, c, a, s]['age'])) for c in cells for s in TUNING)
BEST = {}
for g, cells in GROUPS.items():
    one = min(FIXED, key=lambda a: score(g, cells, a))
    BEST[g] = {'best one': dict.fromkeys(cells, one), 'best each': {c: min(FIXED, key=lambda a: score(g, [c], a)) for c in cells}}
def pick(g, c, a): return BEST[g][a][c] if a in BEST[g] else a
def get(g, c, a, s, field='age'): return float(R[g, c, pick(g, c, a), s][field])
def ratio(g, a, b='v11', cells=None):
    cells = cells or GROUPS[g]
    v = [st.fmean(math.log(get(g, c, a, s) / get(g, c, b, s)) for c in cells) for s in SEEDS]
    m = st.fmean(v); h = t_quantile(.975, len(v) - 1) * st.stdev(v) / len(v) ** .5
    return tuple(map(math.exp, (m, m - h, m + h)))
def text(x): return '%.3f [%.3f, %.3f]' % x
def mean(g, a, field): return st.fmean(get(g, c, a, s, field) for c in GROUPS[g] for s in SEEDS)
if __name__ == '__main__':
    print('seeds', SEEDS[0], 'to', SEEDS[-1], len(SEEDS), 'tuning', len(TUNING), 'rows', len(R), len(T))
    for g, cells in GROUPS.items():
        print(f'\n{g}: age of v11 / arm, below 1 the choice of v11 has the younger data')
        print('| Arm | v11 / arm | v11 younger in | Lowest | Highest | Share | Frames for each Beacon | Gateway s/h |\n|---|---|---:|---|---|---:|---:|---:|')
        for a in (*ARMS, 'best one', 'best each'):
            by = sorted((ratio(g, 'v11', a, [c])[0], c) for c in cells)
            print(f'| {a} | {text(ratio(g, "v11", a))} | {sum(x < 1 for x, _ in by)} of {len(by)} | {by[0][0]:.2f} {by[0][1]} | {by[-1][0]:.2f} {by[-1][1]} | {100 * mean(g, a, "share"):.1f} | {480 / mean(g, a, "beacons_h"):.1f} | {mean(g, a, "gw_s_h"):.1f} |')
        print('best one', next(iter(BEST[g]['best one'].values())), '| best each', BEST[g]['best each'])
    if sys.argv[1:] == ['all']:
        for g, cells in GROUPS.items():
            names = (*list(ARMS)[1:], 'best each')
            print(f'\n{g}: v11 / arm\n| Network |', ' | '.join(names), '|\n|---|' + '---|' * len(names))
            for c in cells: print('|', c, '|', ' | '.join(text(ratio(g, 'v11', a, [c])) for a in names), '|')
