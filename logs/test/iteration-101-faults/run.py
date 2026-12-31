"""run.py OUT ENGINE LOCK SEEDS CELLS ARM[:k=v,k=v] ...   cells: joint | stable | list. Two processes under one lock."""
import sys,os,csv,subprocess,tempfile,json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R=Path(__file__).resolve().parents[3]; sys.path.insert(0,str(R))
from tools import v11_unseen_study as v, v10_study as p7, v9_study
from tools.wire_v11_comparison import engine_csv
W=json.load(open(R/'logs/test/iteration-095-plan-9-settings.json'))['winners']
F=p7.FROZEN_SETTINGS
MIX={}
def opts(cell,arm):
    base,_,mod=arm.partition(':')
    extra=dict(x.split('=') for x in mod.split(',') if x)
    if cell in v.CELLS: o=v.options_for(cell,8,'v11' if base=='v11' else 'dense',W[f'{cell}:8'])
    else:
        if base=='cal':
            return p7.options_for(cell,'dense',F['settings'][cell]['dense'])|{'queue_depth':8,'count_refused':1,'newest_first':1,'hold_newest':1,'fixed_launch':1}|extra, p7.ARMS['dense'][:2]
        o=v9_study.CELLS[cell]|p7.RULE|{'queue_depth':8,'count_refused':1,'newest_first':1,'hold_newest':1,'frame_format':'v10','rescue':3,'drain':1}
    return o|extra, p7.ARMS['v10' if base=='v11' else 'dense'][:2]
def one(j):
    eng,cell,arm,seed=j; o,(acc,sf)=opts(cell,arm)
    with tempfile.TemporaryDirectory(prefix='d1-') as d:
        f=Path(d)/'s.txt'; f.write_text(v.scenario_text(o))
        r=subprocess.run([eng,'--scenario',f,'--sf-policy',sf,'--access',acc,'--seed',str(seed),'--out',d],capture_output=True,text=True)
        if r.returncode: raise SystemExit(f'{j} {r.stderr}')
        (run,),(pw,),cl=(engine_csv(Path(d)/f'{n}.csv') for n in('run','power','power_clients'))
    m=v.metrics((run,pw,cl),None)
    return dict(cell=cell,arm=arm,seed=seed,age=m['age'],worst10=m['worst10'],best50=m['best50'],share=m['delivery_share'],two=m['over_two_periods'])
if __name__=='__main__':
    out,eng,lock,seeds,cells,*arms=sys.argv[1:]
    if os.environ.get('D1L')!='1':
        os.environ['D1L']='1'; os.execvp('lockf',['lockf','-k',f'/tmp/heavy{lock}.lock',sys.executable,*sys.argv])
    n0,n1=map(int,seeds.split('-')); cs=v.JOINT if cells=='joint' else v9_study.PLANE if cells=='stable' else MIX if cells=='mix' else cells.split(',')
    done=set()
    if Path(out).exists(): done={(r['cell'],r['arm'],int(r['seed'])) for r in csv.DictReader(open(out))}
    jobs=[(eng,c,a,904000+s) for s in range(n0,n1+1) for c in cs for a in arms if (c,a,904000+s) not in done]
    with open(out,'a',newline='') as fh, ThreadPoolExecutor(int(os.environ.get("D1N","1"))) as ex:
        w=csv.DictWriter(fh,['cell','arm','seed','age','worst10','best50','share','two'])
        if not done: w.writeheader()
        for r in ex.map(one,jobs): w.writerow(r); fh.flush()
