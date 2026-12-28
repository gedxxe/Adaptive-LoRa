import sys,math,statistics as st,tempfile,subprocess,itertools
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0,'<SCRATCH>/tree')
from tools import v9_study as v
from tools.v8_study import read_row
ENG='<SCRATCH>/bin/x'
def run(cell,arm,setting,seed,extra=None,engine=ENG,want='powered_age_norm'):
    acc,sf,_=v.ARMS[arm]
    o=v.options_for(cell,arm,setting)
    for k,val in (extra or {}).items():
        if val is None: o.pop(k,None)
        else: o[k]=val
    with tempfile.TemporaryDirectory(prefix='c6-') as d:
        p=Path(d); (p/'s').write_text(''.join(f'{k}={w}\n' for k,w in o.items()))
        r=subprocess.run([engine,'--scenario',str(p/'s'),'--sf-policy',sf,'--access',acc,'--seed',str(seed),'--out',d],capture_output=True,text=True)
        if r.returncode: raise RuntimeError(r.stderr)
        row=read_row(p/'run.csv')|read_row(p/'power.csv')
        assert row['feasible']=='1'
        return {k:float(row[k]) for k in ('powered_age_norm','app_delivery_ratio','gw_tx_s_per_h','client_tx_s_per_h_mean')}
def frozen(cell,arm): return v.FROZEN_SETTINGS['settings'][cell].get(arm)
POOL=ThreadPoolExecutor(2)
def ages(cell,arm,setting,seeds,extra=None,engine=ENG):
    return list(POOL.map(lambda s: run(cell,arm,setting,s,extra,engine),seeds))
def gm(rows): return math.exp(st.fmean(math.log(r['powered_age_norm']) for r in rows))
def ratio(a,b):
    d=[math.log(x['powered_age_norm']/y['powered_age_norm']) for x,y in zip(a,b)]
    m=st.fmean(d); h=(st.stdev(d)/math.sqrt(len(d))*{20:2.093,16:2.131,10:2.262,14:2.160,12:2.201}[len(d)])
    return f'{math.exp(m):.3f} [{math.exp(m-h):.3f}, {math.exp(m+h):.3f}]'
def tune(cell,arm,settings,seeds,extra=None):
    """settings: list of (setting, extra)"""
    best=None
    for s,e in settings:
        g=gm(ages(cell,arm,s,seeds,{**(extra or {}),**e}))
        if best is None or g<best[0]: best=(g,s,e)
    return best
