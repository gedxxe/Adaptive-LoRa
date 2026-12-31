"""The second implementation (tools/independent_model) with its detailed calendar. MODEL. Python only, one process.

    second_model.py calibrate       the rebuilt calendar against the 40 archived rows of iteration 092
    second_model.py run ROWS.csv    all arms, a stopped run goes on
    second_model.py ratios          the tables from second-model-rows.csv
    second_model.py check           runs four archived rows again

The script of the archived calendar was not kept. This one is rebuilt from the text of tools/independent_model/README.md and the engine guide:
frames of 15 s, each Client at most once in a frame and at most 32 slots, first slot after 955.424 ms, 620 ms free at the end,
a token bucket of 2.862208 s in place of frame spacing ("bucket"), and a rule for repeats that protects the next sample ("protect").
"""
import csv, math, random, statistics as st, sys
from functools import lru_cache
from pathlib import Path
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT / 'tools/independent_model'), str(ROOT)]
import simulator as m
from tools.experiments.stats import t_quantile
END, WARM, SEEDS, DEPTH = 24 * m.HOUR, 4 * m.HOUR, range(50100, 50110), 2.862208
CELLS = ((128, .007), (128, .01), (128, .02), (128, 0.), (64, .01), (64, .02), (64, 0.), (128, .005))  # The first four are the question.
POWER = {64: 1., 128: .5}; REPEATS = 2  # Published settings of wire v9, without extra SF steps.
ARMS = ('adaptive_1.0', 'adaptive_0.75', 'simple_1.0', 'bucket_0.75', 'protect_0.75')
channel = lru_cache(maxsize=4)(lambda n, seed, slope: m.Channel(seed, n, END, slope, 1.))
@lru_cache(maxsize=2)
def table(n, seed):
    links = channel(n, seed, .75).links; w = [(900 / x.period) ** POWER[n] for x in links]
    turns = [((i + 1) / n / a, i) for i, a in enumerate(w)]; out = []
    for k in range(math.ceil(END / 15)):
        t, stop, used, new = k * 15 + .955424, k * 15 + 14.38, 0, []
        for turn, i in sorted(turns):
            length = m.AIR[links[i].level] + .14
            if used < 32 and t + length <= stop + 1e-9:
                if t < END: out.append((k, t, i))
                used += 1; t += length; turn += 1 / w[i]
            new.append((turn, i))
        turns = new
    return out
# Candidates for the protection of the next sample. q: frames of 15 s that the airtime of a packet needs, a / r: the same in seconds.
RULES = {'guide': lambda t, k, last, q, a, r, nx, c: k - last < q or q > 1 and t + (q - 1) * 15 > nx,
         'guide without spacing': lambda t, k, last, q, a, r, nx, c: q > 1 and t + (q - 1) * 15 > nx,
         'spacing and airtime': lambda t, k, last, q, a, r, nx, c: k - last < q or t + a / r > nx,
         'credit at the next sample': lambda t, k, last, q, a, r, nx, c: c - a + r * (nx - t) < a + 2,
         'half the airtime': lambda t, k, last, q, a, r, nx, c: t + a / r / 2 > nx}
RULE = 'guide'
def detailed(n, duty, seed, rule):
    ch = channel(n, seed, .75); links = ch.links; rng = random.Random(seed ^ 0x41E242); age = m.Age(links, WARM, END)
    latest, used, credit, at, last, r = [-1] * n, [0] * n, [0.] * n, [0.] * n, [-99] * n, duty - DEPTH / m.HOUR
    for k, t, i in table(n, seed):
        sf = links[i].level; a = m.AIR[sf]; number = links[i].sample(t)
        if number > latest[i]: latest[i] = number; used[i] = 0
        if number < 0 or used[i] > REPEATS: continue
        if duty:
            c = credit[i] = min(DEPTH, credit[i] + r * (t - at[i])); at[i] = t
            if c + 1e-9 < a + 2: continue
            if used[i] and rule and RULES[rule](t, k, last[i], max(1, math.ceil(a / r / 15 - 1e-12)), a, r, links[i].generated(number + 1), c): continue
            credit[i] = c - a
        last[i] = k; used[i] += 1
        if ch.receive(i, sf, t, rng.random) is not None: age.accept(i, number, t + a)
    return age.mean()
SIMPLE = {}
def simple(n, duty, seed):  # The first calendar of the second model, tuned as in tune.py on seeds 50000 to 50003.
    if (n, duty) not in SIMPLE:
        grid = [(p, x, k) for p in (.5, .75, 1.) for x in range(4) for k in range(3)]
        SIMPLE[n, duty] = min(grid, key=lambda s: st.mean(m.calendar(channel(n, d, 1.), duty, 1.168, d, WARM, END, *s) for d in range(50000, 50004)))
        print('simple calendar', n, duty, SIMPLE[n, duty], flush=True)
    return m.calendar(channel(n, seed, 1.), duty, 1.168, seed, WARM, END, *SIMPLE[n, duty])
def age(arm, n, duty, seed):
    kind, slope = arm.split('_')
    if kind == 'adaptive': return m.Adaptive(channel(n, seed, float(slope)), duty, 1.168, seed, WARM, END).run()
    return simple(n, duty, seed) if kind == 'simple' else detailed(n, duty, seed, RULE if kind == 'protect' else None)
def ci(v):
    c, h = st.fmean(v), t_quantile(.975, len(v) - 1) * st.stdev(v) / len(v) ** .5
    return '%.3f [%.3f, %.3f]' % tuple(map(math.exp, (c, c - h, c + h)))
def main():
    old = list(csv.DictReader(open(HERE.parent / 'iteration-092-independent-model-calendar-sensitivity.csv')))
    mode = sys.argv[1]
    if mode == 'calibrate':
        for rule in (None, *RULES):
            col = 'protect_next' if rule else 'bucket'
            d = [math.log(detailed(int(r['clients']), float(r['duty']), int(r['seed']), rule) / float(r[col])) for r in old if rule is None or float(r['duty'])]
            print(f'{rule or "bucket"}: {len(d)} rows, mean {100 * st.fmean(d):+.3f} %, largest {100 * max(map(abs, d)):.3f} %', flush=True)
    elif mode == 'run':
        path = Path(sys.argv[2]); done = {tuple(r[:4]) for r in csv.reader(open(path))} if path.exists() else set()
        with open(path, 'a') as f:
            w = csv.writer(f, lineterminator='\n')
            if not done: w.writerow(('clients', 'duty', 'arm', 'seed', 'age'))
            for n, duty in CELLS:
                for arm in ARMS:
                    for seed in SEEDS:
                        if (str(n), str(duty), arm, str(seed)) not in done: w.writerow((n, duty, arm, seed, f'{age(arm, n, duty, seed):.9f}')); f.flush()
    else:
        R = {(int(r['clients']), float(r['duty']), r['arm'], int(r['seed'])): r['age'] for r in csv.DictReader(open(HERE / 'second-model-rows.csv'))}
        if mode == 'check':
            jobs = [(128, .007, 'adaptive_0.75', 50103), (128, .01, 'protect_0.75', 50107), (128, .02, 'bucket_0.75', 50101), (64, .01, 'adaptive_0.75', 50100)]
            print(sum(f'{age(a, n, d, s):.9f}' == R[n, d, a, s] for n, d, a, s in jobs), 'of', len(jobs), 'rows equal'); return
        v = lambda c, a, b: ci([math.log(float(R[*c, a, s]) / float(R[*c, b, s])) for s in SEEDS])
        print('| Clients | Limit | Adaptive / detailed, both 0.75 dB | without the protection | Adaptive 1.0 dB / detailed 0.75 dB | Adaptive / simple, both 1.0 dB | Ages |\n|---:|---:|---|---|---|---|---|')
        for c in CELLS:
            print('|', c[0], '|', f'{100 * c[1]:g} %' if c[1] else 'none', '|', ' | '.join((v(c, 'adaptive_0.75', 'protect_0.75'), v(c, 'adaptive_0.75', 'bucket_0.75'), v(c, 'adaptive_1.0', 'protect_0.75'), v(c, 'adaptive_1.0', 'simple_1.0'))), '|',
                  ' / '.join('%.3f' % st.fmean(float(R[*c, a, s]) for s in SEEDS) for a in ('adaptive_0.75', 'protect_0.75')), '|')
if __name__ == '__main__': main()
