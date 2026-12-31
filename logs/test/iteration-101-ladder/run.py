"""Development runs of the ladder of iteration 101, MODEL. One run at a time. A stopped run goes on with the same command.

    run.py ENGINE OUT.csv CELLS SEEDS ARM...   cells: joint | stable | list, seeds: 904001-904012

ENGINE is built with engine.patch. The arms stock0 and cal0 need the engine without it, in a call of their own.
"""
import csv, json, subprocess, sys, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT))
from tools import v11_unseen_study as s, v10_study as p7
from arms import ARMS
WIN = json.load(open(ROOT / 'logs/test/iteration-095-plan-9-settings.json'))['winners']
SET7 = json.load(open(ROOT / 'tools/experiments/configs/v10_settings.json'))['settings']
def options(cell, arm):
    kind, extra = ARMS[arm]
    if cell in s.CELLS:
        o = s.options_for(cell, 8, kind, tuple(WIN[f'{cell}:8']) if kind == 'dense' else None)
        step = WIN[f'{cell}:8'][1]
    else:
        base = 'dense' if kind == 'dense' else 'v10'
        o = p7.options_for(cell, base, SET7[cell]['dense'] if kind == 'dense' else None)
        o = o | {'queue_depth': 8, 'count_refused': 1, 'newest_first': 1, 'hold_newest': 1}
        if kind != 'dense': o = o | {'rescue': 3, 'drain': 1}
        else: o = o | {'fixed_launch': 1}
        step = SET7[cell]['dense'][1]
    extra = dict(extra)
    if extra.pop('NEWEST', 0): o = s.options_for(cell, 0, kind, tuple(WIN[f'{cell}:0']) if kind == 'dense' else None)
    if extra.pop('STEP', 0): extra['x_step'] = step
    return o | extra, ('FIXED_TDMA', 'FIXED_LINK') if kind == 'dense' else ('ADAPTIVE', 'OUTER_LOOP')
def one(engine, cell, arm, seed):
    o, (access, sf) = options(cell, arm)
    with tempfile.TemporaryDirectory(prefix='ladder-') as d:
        Path(d, 's.txt').write_text(s.scenario_text(o))
        r = subprocess.run([engine, '--scenario', d + '/s.txt', '--sf-policy', sf, '--access', access, '--seed', str(seed), '--out', d], capture_output=True, text=True)
        if r.returncode: raise RuntimeError(f'{cell} {arm} {seed}: {r.stderr[-400:]}')
        rd = lambda n: [x for x in csv.DictReader(l for l in open(f'{d}/{n}.csv') if l[0] != '#')]
        run, power = rd('run')[0], rd('power')[0]
    return [cell, arm, seed, power['powered_age_norm'], int(run['delivered_distinct']) / int(run['generated']), run['data_tx'], run['data_rx_ok'], run['frames_sent_per_h'], run['gw_tx_s_per_h']]
if __name__ == '__main__':
    engine, out, cells, seeds, *arms = sys.argv[1:]
    engine, out = str(Path(engine).resolve()), Path(out)
    cells = {'joint': s.JOINT, 'stable': tuple(p7.CELLS)}.get(cells) or cells.split(',')
    lo, hi = map(int, seeds.split('-')); done = set()
    if out.exists(): done = {(r['cell'], r['arm'], int(r['seed'])) for r in csv.DictReader(open(out))}
    else: out.write_text('cell,arm,seed,age,share,tx,rx,beacons_h,gw_s_h\n')
    for job in [(c, m, x) for x in range(lo, hi + 1) for m in arms for c in cells if (c, m, x) not in done]:
        row = one(engine, *job)
        with open(out, 'a') as f: f.write(','.join(map(str, row)) + '\n')
