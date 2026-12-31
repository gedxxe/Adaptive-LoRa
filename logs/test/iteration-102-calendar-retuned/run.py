"""The tuned calendar of plan 7 tuned again with the options of plan 9, in the 11 basic networks of the claim. MODEL.

    run.py ENGINE FOLDER tune     writes tuning.csv and settings.json, a stopped run goes on
    run.py ENGINE FOLDER run      needs settings.json in FOLDER, writes rows.csv
    run.py ENGINE FOLDER check    runs one seed of each network and arm again and compares it with rows.csv.gz of this folder

ENGINE is that of c5998a88 without a patch. One engine runs at a time. A setting is (repeats, SF steps, newest first, weight of the
period, weight of the slot length, hold in s, distance of the syncs in s, guard in us for each second of hold, airtime limit in the table).
"""
import csv, gzip, json, math, statistics as st, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parents[2])]
from tools import v10_study as p7
CELLS = ('64-1', '64-2', '64-5', '64-10', '64-none', '128-07', '128-1', '128-2', '128-5', '128-10', '128-none')
TUNING, SEEDS = range(1, 9), range(9900, 9940)
LADDER = (*p7.LADDERS['dense'], (32, 200), (0, 1))
OLD = {c: tuple(p7.FROZEN_SETTINGS['settings'][c]['dense']) for c in CELLS}
FIELDS = ('age', 'delivery', 'older_than_2', 'gateway_tx_s_h', 'client_tx_s_h')
def calendar(cell, x, extra={}):
    o = p7.options_for(cell, 'dense', x[:7]) | {'fixed_guard_us': x[7] * x[5], 'fixed_launch': 1} | extra
    return 'dense', o | ({'fixed_airtime': 1} if x[8] else {})
def v11(cell, extra={}): return 'v10', p7.options_for(cell, 'v10') | {'rescue': 3, 'drain': 1} | extra
def run(engine, spec, seed): return p7.study6.run_engine(engine, 'retuned', p7.ARMS[spec[0]][:2], spec[1], seed, p7.FIELDS)
def steps(x):
    for i, ladder in enumerate(LADDER):
        if i != 2:  # The queue holds one record, so its order does not matter.
            at = ladder.index(x[i])
            for j in (at - 1, at + 1):
                if 0 <= j < len(ladder): yield (*x[:i], ladder[j], *x[i + 1:])
def tune(engine, out):
    ages, path = {}, out / 'tuning.csv'
    if path.exists():
        for r in csv.reader(open(path)):
            if len(r) == 4 and r[0] != 'cell': ages[r[0], tuple(json.loads(r[1])), int(r[2])] = float(r[3])
    f = open(path, 'a'); w = csv.writer(f, lineterminator='\n')
    if not ages: w.writerow(('cell', 'setting', 'seed', 'log_age'))
    def score(c, x):
        for s in TUNING:
            if (c, x, s) not in ages:
                ages[c, x, s] = math.log(run(engine, calendar(c, x), s)['age']); w.writerow((c, json.dumps(x), s, repr(ages[c, x, s]))); f.flush()
        return st.fmean(ages[c, x, s] for s in TUNING)
    chosen = {}
    for c in CELLS:
        ends = []
        for hold in (OLD[c][5], 960):  # Two starts: the setting of plan 7 and the same with a hold of 960 s, both with 32 us/s.
            best = (*OLD[c][:5], hold, OLD[c][6], 32, 0)
            while True:
                x = min((best, *steps(best)), key=lambda y: score(c, y))
                if x == best: break
                best = x
            ends.append(best)
        chosen[c] = min(ends, key=lambda y: score(c, y)); print(c, OLD[c], '->', chosen[c], flush=True)
        (out / 'settings.json').write_text(json.dumps(chosen))
def arms(settings):
    drift = {'clock_drift_ppm': 16}
    return {'v11': v11, 'published': lambda c: ('dense', p7.options_for(c, 'dense', OLD[c])), 'retuned': lambda c: calendar(c, settings[c]),
            'v11_16ppm': lambda c: v11(c, drift), 'retuned_16ppm': lambda c: calendar(c, settings[c], drift)}
def main():
    engine, out, mode = str(Path(sys.argv[1]).resolve()), Path(sys.argv[2]), sys.argv[3]
    if mode == 'tune': return tune(engine, out)
    table = arms({c: tuple(x) for c, x in json.loads(((HERE if mode == 'check' else out) / 'settings.json').read_text()).items()})
    row = lambda c, a, s: [c, a, str(s), *(f'{v:.12g}' for v in map(run(engine, table[a](c), s).get, FIELDS))]
    if mode == 'check':
        with gzip.open(HERE / 'rows.csv.gz', 'rt') as f: old = {tuple(r[:3]): r for r in csv.reader(f)}
        jobs = [(c, a, 9900 + (7 * i + j) % 40) for i, c in enumerate(CELLS) for j, a in enumerate(table)]
        print(sum(row(*j) == old[tuple(map(str, j))] for j in jobs), 'of', len(jobs), 'rows equal'); return
    with open(out / 'rows.csv', 'w') as f:
        w = csv.writer(f, lineterminator='\n'); w.writerow(('cell', 'arm', 'seed', *FIELDS))
        for a in table:
            for c in CELLS:
                for s in SEEDS: w.writerow(row(c, a, s))
if __name__ == '__main__': main()
