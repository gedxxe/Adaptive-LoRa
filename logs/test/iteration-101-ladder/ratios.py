"""Ratios of the ladder from the archived rows, geometric mean, 95 % Student t over the seeds that have all cells.

    ratios.py ROWS.csv[.gz]     each arm against the schedule and the calendar of the same queue, and the steps
    ratios.py return FOLDER     the return test after a restart of the Gateway
"""
import csv, gzip, math, re, statistics as st, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tools.experiments.stats import t_quantile
def load(paths):
    return {(r['cell'], r['arm'], r['seed']): r for p in paths for r in csv.DictReader((gzip.open if p.endswith('.gz') else open)(p, 'rt'))}
def cmp(R, a, b, cells=None):
    keys = [(c, x) for (c, m, x) in R if m == a and (c, b, x) in R and (not cells or c in cells)]
    seeds = sorted({x for _, x in keys}); allc = {c for c, _ in keys}
    seeds = [x for x in seeds if sum(1 for c, y in keys if y == x) == len(allc)]
    l = lambda c, x: math.log(float(R[c, a, x]['age']) / float(R[c, b, x]['age']))
    v = [st.fmean(l(c, x) for c in allc) for x in seeds]
    m = st.fmean(v); h = t_quantile(.975, len(v) - 1) * st.stdev(v) / math.sqrt(len(v)) if len(v) > 1 else float('nan')
    w = max((st.fmean(l(c, x) for x in seeds), c) for c in allc); lo = min((st.fmean(l(c, x) for x in seeds), c) for c in allc)
    sh = st.fmean(float(R[c, a, x]['share']) - float(R[c, b, x]['share']) for c in allc for x in seeds)
    return m, h, w, lo, sh, len(allc), len(seeds)
STEPS = (('hear', 'stock'), ('hear_q9', 'hear'), ('hear_q9_free', 'hear_q9'), ('all_now', 'hear_q9_free'))
def line(R, a, b):
    m, h, w, lo, sh, n, k = cmp(R, a, b)
    band = f'[{math.exp(m-h):.3f}, {math.exp(m+h):.3f}]' if k > 1 else '[one seed]'
    print(f'{a:24s} / {b:12s} {math.exp(m):.3f} {band} worst {math.exp(w[0]):.3f} {w[1]} best {math.exp(lo[0]):.3f} {lo[1]} share {100*sh:+.2f} cells {n} seeds {k}')
def returns(folder):
    names = ('t4-sf9-c0', 't1-sf9-c0', 't4-sf10-c0', 't1-sf10-c0', 't1-sf10-c2.5')
    T = {}
    for name in names:
        text = Path(folder, f'ret-{name}.txt').read_text()
        T[name] = [list(map(float, re.findall(p, text))) for p in (r'record_mean_s=(\d+)', r'first_s=(\d+)', r'next_1800_s=(\d+)')]
    for name in names:
        x = [math.log(a / b) for a, b in zip(T[name][0], T[names[0]][0])]
        m = st.fmean(x); h = t_quantile(.975, len(x) - 1) * st.stdev(x) / math.sqrt(len(x))
        print(f'{name:13s} mean {st.fmean(T[name][0]):.0f} s, ratio {math.exp(m):.3f} [{math.exp(m-h):.3f}, {math.exp(m+h):.3f}], first Beacon {st.fmean(T[name][1]):.0f} s, Beacons in 1,800 s {st.fmean(T[name][2]):.1f}, seeds {len(x)}')
if __name__ == '__main__':
    if sys.argv[1] == 'return': returns(sys.argv[2]); sys.exit()
    R = load(sys.argv[1:]); arms = list(dict.fromkeys(k[1] for k in R))
    for a in arms:
        for b in ('n_stock', 'n_cal') if a.startswith('n_') else ('stock', 'cal'):
            if a != b and b in arms: line(R, a, b)
    print('Steps')
    for a, b in STEPS:
        if a in arms and b in arms: line(R, a, b)
