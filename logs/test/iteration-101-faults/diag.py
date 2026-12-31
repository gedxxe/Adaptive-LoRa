import sys,subprocess,tempfile
sys.argv=[sys.argv[0]]+sys.argv[1:]
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent)); from run import *
eng,seed,arm,*cells=sys.argv[1:]; T={}
for c in cells:
    o,(acc,sf)=opts(c,arm)
    with tempfile.TemporaryDirectory() as d:
        f=Path(d)/'s'; f.write_text(v.scenario_text(o))
        r=subprocess.run([eng,'--scenario',f,'--sf-policy',sf,'--access',acc,'--seed',seed,'--out',d],capture_output=True,text=True)
        T[c]={l.split()[0]:float(l.split()[1]) for l in r.stderr.splitlines() if len(l.split())==2}
for k in sorted(set().union(*T.values())): print(f'{k:36}',*(f'{T[c].get(k,0):10.0f}' for c in cells))
