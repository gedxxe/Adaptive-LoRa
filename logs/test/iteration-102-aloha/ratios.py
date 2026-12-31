"""Tables of v11 against pure ALOHA from the archived rows, geometric mean, 95 % Student t over the seeds.

    ratios.py         the headline table
    ratios.py all     also every pair of arms, shares, ladder arms, division of the networks and the 123 basic cells
"""
import csv, gzip, math, statistics as st, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; LOGS = HERE.parent; sys.path[:0] = [str(LOGS.parents[1])]
from tools.experiments.stats import t_quantile
from tools import v11_unseen_study as p9
R = {(r['cell'], r['arm'], r['seed']): r for p in (HERE / 'rows.csv.gz', LOGS / 'iteration-101-ladder/rows.csv.gz') for r in csv.DictReader(gzip.open(p, 'rt'))}
J = p9.JOINT; E9 = [str(s) for s in range(902001, 902013)]; L = [str(s) for s in range(904001, 904013)]
def cmp(a, b, seeds, cells=J):
    l = {(c, s): math.log(float(R[c, a, s]['age']) / float(R[c, b, s]['age'])) for c in cells for s in seeds}
    v = [st.fmean(l[c, s] for c in cells) for s in seeds]; m = st.fmean(v); h = t_quantile(.975, 11) * st.stdev(v) / 12 ** .5
    by = sorted((math.exp(st.fmean(l[c, s] for s in seeds)), c) for c in cells)
    return '%.3f [%.3f, %.3f]' % tuple(map(math.exp, (m, m - h, m + h))), by
share = lambda a, seeds=E9: 100 * st.fmean(float(R[c, a, s]['share']) for c in J for s in seeds)
def corr(x, y):
    rk = lambda v: [sorted(v).index(q) + (v.count(q) - 1) / 2 for q in v]; return st.correlation(rk(x), rk(y))
HEAD = (('v11 as it is', 'v11', 'aloha'), ('v11 with 6 dB capture in shared slots', 'v11_cap', 'aloha'),
        ('v11 as it is, one common ALOHA setting', 'v11', 'common'), ('v11 with the newest sample only', 'n_v11', 'aloha'))
if __name__ == '__main__':
    print('| v11 / ALOHA | ALOHA with 6 dB capture | ALOHA without capture, tuned again |\n|---|---|---|')
    for name, a, b in HEAD: print('|', name, '|', ' | '.join(cmp(a, f'{b}_{m}', E9)[0] for m in ('cap', 'nocap')), '|')
    if sys.argv[1:] != ['all']: sys.exit()
    for v in ('v11', 'v11_cap', 'n_v11', 'n_v11_cap'):
        for a in ('aloha_cap', 'aloha_nocap', 'aloha_capset_nocap', 'common_cap', 'common_nocap'):
            t, by = cmp(v, a, E9); print(v, '/', a, t, 'best', by[:2], 'worst', by[-2:], 'cells below 1:', sum(x < 1 for x, _ in by))
    for a, b in (('v11_cap', 'v11'), ('aloha_nocap', 'aloha_cap'), ('common_cap', 'aloha_cap'), ('common_nocap', 'aloha_nocap'), ('n_v11', 'v11')):
        t, by = cmp(a, b, E9); print(a, '/', b, t, by[0], by[-1])
    for a in dict.fromkeys(k[1] for k in R if k[2] == '902001'):
        print(a, 'share %.1f' % share(a), 'client tx s/h %.2f' % st.fmean(float(R[c, a, s]['client_tx_s_h']) for c in J for s in E9))
    for a in ('stock', 'hear', 'queue9', 'keep', 'hear_q9', 'hear_q9_free', 'all', 'n_stock', 'n_keep', 'n_hear', 'cal'):
        t, by = cmp(a, 'aloha_cap', L); print('904:', a, '/ aloha_cap', t, by[0], by[-1])
    ratio = {c: x for x, c in cmp('v11', 'aloha_cap', E9)[1]}
    for k in ('clients', 'ppm', 'weak', 'shift', 'walk', 'fast_share', 'drop', 'burst'): print('rank correlation', k, round(corr([p9.CELLS[c][k] for c in J], [ratio[c] for c in J]), 2))
    sh = {c: st.fmean(float(R[c, 'v11', s]['share']) for s in E9) for c in J}; al = {c: st.fmean(float(R[c, 'aloha_cap', s]['share']) for s in E9) for c in J}
    print('rank correlation share of v11', round(corr([sh[c] for c in J], [ratio[c] for c in J]), 2))
    for c in sorted(J, key=ratio.get): print(c, round(ratio[c], 2), 'share v11 %.2f aloha %.2f' % (sh[c], al[c]), {k: p9.CELLS[c][k] for k in ('clients', 'ppm', 'weak', 'shift', 'walk')})
    for w in p9.SHARES: print('weak', w, [round(st.geometric_mean([(cmp(v, 'aloha_cap', E9, [c])[1][0][0]) for c in J if p9.CELLS[c]['weak'] == w]), 2) for v in ('v11', 'n_v11')])
    rd = lambda p: list(csv.DictReader(gzip.open(LOGS / p, 'rt')))
    N = {(r['cell'], r['seed']): r for r in rd('iteration-101-basic-rows.csv.gz')}; B = {}
    for r in rd('iteration-093-wire-v10-runs.csv.gz'):
        if r['arm'] == 'aloha' and (r['cell'], r['seed']) in N: q = N[r['cell'], r['seed']]; B.setdefault(r['cell'], []).append((math.log(float(q['age']) / float(r['age'])), float(q['delivery']), float(r['delivery'])))
    b = {c: (math.exp(st.fmean(x[0] for x in v)), st.fmean(x[1] for x in v), st.fmean(x[2] for x in v)) for c, v in B.items()}
    print('123 cells: v11 younger in', sum(v[0] < 1 for v in b.values()), 'of', len(b))
    print('123 cells: least share of v11', sorted((round(v[1], 2), c, round(v[0], 2)) for c, v in b.items())[:8])
    for lo, hi in ((0, .3), (.3, .5), (.5, .7), (.7, .9), (.9, 1.01)):
        x = [ratio[c] for c in J if lo <= sh[c] < hi]; y = [v[0] for v in b.values() if lo <= v[1] < hi]; g = lambda z: '%d cells, %.2f' % (len(z), st.geometric_mean(z)) if z else 'none'
        print('share of v11', lo, hi, 'joint', g(x), '| basic', g(y))
