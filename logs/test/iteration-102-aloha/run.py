"""Pure ALOHA with and without capture, tuned per cell and with one common setting, against wire v11 with and without capture. MODEL.

    run.py ENGINE FOLDER tune cap|nocap     writes tuning-*.csv and settings-*.json, a stopped run goes on
    run.py ENGINE FOLDER run                needs both settings files in FOLDER, writes rows.csv

ENGINE is built with engine.patch. Grid, tuning seeds and steps are those of tools/v11_joint_aloha.py. Tuned per cell: 80 settings on
seeds 902101-902104, the best eight on 902101-902108, then steps. Common: the same on the mean over the cells.
"""
import csv, json, math, statistics as st, subprocess, sys, tempfile, threading
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT)]
from tools import v11_unseen_study as p9, v10_study as p7
GRID = tuple((sf, d, n, g, o) for sf in range(7, 11) for d in (5, 15) for o in (0, 1) for n, g in ((1, 20), (2, 20), (2, 60), (4, 20), (4, 60)))
CAPTURE = {'cap': 6, 'nocap': 100000}
ENGINE, OUT = str(Path(sys.argv[1]).resolve()), Path(sys.argv[2])
def aloha(cell, x, mode):
    sf, delay, sends, gap, order = x
    o = p9.options_for(cell, 8, 'v10') | {'frame_format': 'handshake'}
    for k in (*p7.RULE, 'drain'): o.pop(k, None)
    if not order: o.pop('hold_newest', None)
    return o | {'newest_first': order, 'aloha_sf': sf, 'aloha_delay_max_s': delay, 'aloha_sends': sends, 'aloha_gap_s': gap, 'capture_db': CAPTURE[mode]}
def run(o, access, sf, seed):
    with tempfile.TemporaryDirectory(prefix='d2a-') as d:
        d = Path(d); (d / 's.txt').write_text(p9.scenario_text(o))
        r = subprocess.run([ENGINE, '--scenario', d / 's.txt', '--sf-policy', sf, '--access', access, '--seed', str(seed), '--out', d], capture_output=True, text=True)
        if r.returncode: raise RuntimeError(r.stderr[-300:])
        a = next(iter(p9.engine_csv(d / 'run.csv'))); b = next(iter(p9.engine_csv(d / 'power.csv')))
    return float(b['powered_age_norm']), int(a['delivered_distinct']) / int(a['generated']), float(a['client_tx_s_per_h_mean']), int(a['data_tx']), int(a['data_rx_ok']), r.stdout.strip()
def steps(x):
    for i, ladder in enumerate(p7.ALOHA_LADDER):
        at = ladder.index(x[i])
        for j in (at - 1, at + 1):
            if 0 <= j < len(ladder): yield (*x[:i], ladder[j], *x[i + 1:])
def tune(pool, mode):
    cache = OUT / f'tuning-{mode}.csv'; ages = {}
    if cache.exists():
        for r in csv.reader(open(cache)):
            if len(r) == 8: ages[r[0], tuple(map(int, r[1:6])), int(r[6])] = float(r[7])
    out, lock = open(cache, 'a'), threading.Lock()
    def one(j):
        c, x, s = j; v = math.log(run(aloha(c, x, mode), 'ALOHA', 'FIXED_LINK', s)[0])
        with lock: ages[j] = v; out.write(','.join(map(str, (c, *x, s, repr(v)))) + '\n'); out.flush()
    def score(cells, xs, n):
        xs = list(dict.fromkeys(xs)); seeds = range(902101, 902101 + n)
        list(pool.map(one, [(c, x, s) for c in cells for x in xs for s in seeds if (c, x, s) not in ages]))
        return sorted((st.fmean(ages[c, x, s] for c in cells for s in seeds), x) for x in xs)
    chosen = {}
    for name, cells in [(c, (c,)) for c in p9.JOINT] + [('common', p9.JOINT)]:
        ranked = score(cells, (x for _, x in score(cells, GRID, 4)[:8]), 8)
        while True:
            best = ranked[0]; ranked = sorted({*ranked, *score(cells, steps(best[1]), 8)})
            if ranked[0] == best: break
        chosen[name] = best[1]; print(mode, name, best, flush=True)
        (OUT / f'settings-{mode}.json').write_text(json.dumps(chosen))
def arms():
    S = {m: {k: tuple(v) for k, v in json.load(open(OUT / f'settings-{m}.json')).items()} for m in CAPTURE}
    for m in CAPTURE:
        yield f'aloha_{m}', lambda c, m=m: (aloha(c, S[m][c], m), 'ALOHA', 'FIXED_LINK')
        yield f'common_{m}', lambda c, m=m: (aloha(c, S[m]['common'], m), 'ALOHA', 'FIXED_LINK')
    yield 'aloha_capset_nocap', lambda c: (aloha(c, S['cap'][c], 'nocap'), 'ALOHA', 'FIXED_LINK')  # Tuned with capture, run without.
    for name, depth, extra in (('v11', 8, {}), ('v11_cap', 8, {'x_capture': 6}), ('n_v11', 0, {}), ('n_v11_cap', 0, {'x_capture': 6})):
        yield name, lambda c, d=depth, e=extra: (p9.options_for(c, d, 'v11') | e, 'ADAPTIVE', 'OUTER_LOOP')
if __name__ == '__main__':
    with ThreadPoolExecutor(1 if sys.argv[3] == 'tune' else 2) as pool:
        if sys.argv[3] == 'tune': tune(pool, sys.argv[4])
        else:
            table = dict(arms()); jobs = [(c, a, s) for a in table for s in [*range(902001, 902013), *(range(904001, 904013) if a == 'aloha_cap' else ())] for c in p9.JOINT]
            with open(OUT / 'rows.csv', 'w') as f:
                f.write('cell,arm,seed,age,share,client_tx_s_h,tx,rx\n')
                for j, v in zip(jobs, pool.map(lambda j: run(*table[j[1]](j[0]), j[2]), jobs)): f.write(','.join(map(str, (*j, *v[:5]))) + '\n')
