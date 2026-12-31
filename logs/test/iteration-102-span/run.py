"""Development runs of the span length test of iteration 102, MODEL. Two engines at once. A stopped run goes on with the same command.

    run.py ENGINE ROWS.csv SEEDS ARMS [GROUPS]     SEEDS: 902001-902012, ARMS: all | fixed | list, GROUPS: joint8,newest,basic

ENGINE is built with engine.patch.
"""
from concurrent.futures import ThreadPoolExecutor
import csv, subprocess, sys, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT))
from tools import v10_study as p7, v11_unseen_study as p9
FIXED = {f'f{n}': {'v9_frames_min': n, 'v9_frames_max': n} for n in (2, 4, 8, 16, 32)}
ARMS = {'v11': {}, **FIXED, 'air_min': {'x_span': 1}, 'air_full': {'x_span': 2}, 'demand': {'x_span': 3}}
BASIC = tuple(f'{n}-{limit}' for n in (64, 128) for limit in ('05', '07', '1', '2', '5', '10', 'none'))
GROUPS = {'joint8': p9.JOINT, 'newest': p9.JOINT, 'basic': BASIC}
FIELDS = ('age', 'share', 'beacons_h', 'gw_s_h', 'client_s_h', 'tx', 'rx')
def options(group, cell):
    if group == 'basic': return p7.options_for(cell, 'v10') | {'rescue': 3, 'drain': 1}
    return p9.options_for(cell, 8 if group == 'joint8' else 0, 'v11')
def one(engine, job):
    group, cell, arm, seed = job
    with tempfile.TemporaryDirectory(prefix='span-') as d:
        Path(d, 's.txt').write_text(p9.scenario_text(options(group, cell) | ARMS[arm]))
        r = subprocess.run([engine, '--scenario', d + '/s.txt', '--sf-policy', 'OUTER_LOOP', '--access', 'ADAPTIVE', '--seed', str(seed), '--out', d], capture_output=True, text=True)
        if r.returncode: raise RuntimeError(f'{job}: {r.stderr[-400:]}')
        run, power = (next(iter(p9.engine_csv(Path(d, n)))) for n in ('run.csv', 'power.csv'))
    if (run['evidence'], run['feasible'], run['seed']) != ('MODEL', '1', str(seed)): raise RuntimeError(f'{job}: invalid run')
    return power['powered_age_norm'], int(run['delivered_distinct']) / int(run['generated']), run['frames_sent_per_h'], run['gw_tx_s_per_h'], run['client_tx_s_per_h_mean'], run['data_tx'], run['data_rx_ok']
if __name__ == '__main__':
    engine, out = str(Path(sys.argv[1]).resolve()), Path(sys.argv[2])
    lo, hi = map(int, sys.argv[3].split('-'))
    arms = {'all': ARMS, 'fixed': FIXED}.get(sys.argv[4]) or sys.argv[4].split(',')
    groups = sys.argv[5].split(',') if len(sys.argv) > 5 else GROUPS
    done = set()
    if out.exists(): done = {(r['group'], r['cell'], r['arm'], int(r['seed'])) for r in csv.DictReader(open(out))}
    else: out.write_text(','.join(('group', 'cell', 'arm', 'seed', *FIELDS)) + '\n')
    jobs = [j for s in range(lo, hi + 1) for g in groups for c in GROUPS[g] for a in arms if (j := (g, c, a, s)) not in done]
    with ThreadPoolExecutor(2) as pool, open(out, 'a') as f:
        for job, values in zip(jobs, pool.map(lambda j: one(engine, j), jobs)):
            f.write(','.join(map(str, (*job, *values))) + '\n'); f.flush()
