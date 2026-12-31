# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Tables of the test of the announced times from the archived rows, geometric mean, 95 % Student t over the seeds.

    ratios.py         the arms against each other, and the open slots
    ratios.py all     also each network
"""
import csv, gzip, math, statistics as st, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; sys.path[:0] = [str(HERE), str(HERE.parents[2])]
from tools.experiments.stats import t_quantile
from run import ARMS, GROUPS
def load(path): return {(r['group'], r['cell'], r['arm'], int(r['seed'])): r for r in csv.DictReader(gzip.open(path, 'rt'))}
R, OLD = load(HERE / 'rows.csv.gz'), load(HERE.parent / 'iteration-102-span/rows.csv.gz')
SEEDS = sorted({k[3] for k in R})
SAME = sum(R[k]['age'] == OLD[k]['age'] for k in R if k[2] == 'v11')
R.update({k: r for k, r in OLD.items() if k[2] == 'air_full'})
def ratio(g, a, b, cells):
    v = [st.fmean(math.log(float(R[g, c, a, s]['age']) / float(R[g, c, b, s]['age'])) for c in cells) for s in SEEDS]
    m = st.fmean(v); h = t_quantile(.975, len(v) - 1) * st.stdev(v) / len(v) ** .5
    return tuple(map(math.exp, (m, m - h, m + h)))
def text(x): return '%.3f [%.3f, %.3f]' % x
def mean(g, a, f, cells=None): return st.fmean(float(R[g, c, a, s][f]) for c in cells or GROUPS[g] for s in SEEDS)
PAIRS = (('v11', 'blind'), ('v11', 'blind_air'), ('blind', 'blind_air'), ('air_full', 'blind_air'), ('v11', 'air_full'))
if __name__ == '__main__':
    print('rows', len(R), 'seeds', len(SEEDS), 'v11 equal to the rows of the length test', SAME)
    print('| Ratio of the ages |', ' | '.join(GROUPS), '|\n|---|' + '---|' * len(GROUPS))
    for a, b in PAIRS: print(f'| {a} / {b} |', ' | '.join(text(ratio(g, a, b, GROUPS[g])) for g in GROUPS), '|')
    for a, b in PAIRS[:4]:
        for g, cells in GROUPS.items():
            by = sorted((ratio(g, a, b, [c])[0], c) for c in cells)
            print(f'{a} / {b} {g}: below 1 in {sum(x < 1 for x, _ in by)} of {len(by)}, {by[0][0]:.3f} {by[0][1]} to {by[-1][0]:.3f} {by[-1][1]}')
    for n in ('64', '128'):
        cells = [c for c in GROUPS['basic'] if c.startswith(n + '-')]
        print(n, 'Clients:', ', '.join(f'{a} / {b} {text(ratio("basic", a, b, cells))}' for a, b in PAIRS))
    print('| Group | Arm | Delivered, % | Open slots kept in a frame | Open slots offered beside the two reserved | Accepted DATA in open slots, % | Client s/h | Gateway s/h |\n|---|---|---|---|---|---|---|---|')
    for g in GROUPS:
        for a in ARMS:
            opened = 100 * sum(float(R[g, c, a, s]['open_taken']) for c in GROUPS[g] for s in SEEDS) / sum(float(R[g, c, a, s]['rx']) for c in GROUPS[g] for s in SEEDS)
            print(f'| {g} | {a} | {100 * mean(g, a, "share"):.1f} | {mean(g, a, "open_kept"):.2f} | {mean(g, a, "open_offered"):.2f} | {opened:.1f} | {mean(g, a, "client_s_h"):.1f} | {mean(g, a, "gw_s_h"):.1f} |')
    if sys.argv[1:] == ['all']:
        for g, cells in GROUPS.items():
            print(f'\n{g}\n| Network |', ' | '.join(f'{a} / {b}' for a, b in PAIRS[:4]), '|\n|---|' + '---|' * 4)
            for c in cells: print('|', c, '|', ' | '.join(text(ratio(g, a, b, [c])) for a, b in PAIRS[:4]), '|')
