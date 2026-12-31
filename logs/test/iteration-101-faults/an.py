"""an.py REF GROUP FILES... [-v]  ratio of each arm to REF, geometric mean, t interval over seeds. GROUP: joint | stable. Reads .csv and .csv.gz."""
import sys,csv,gzip,math,statistics as st
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[3]))
from tools.experiments.stats import t_quantile
ref,group,*fs=[a for a in sys.argv[1:] if a!='-v']; D={}
if group not in ('joint','stable'): raise SystemExit(__doc__)
for f in fs:
    for r in csv.DictReader((gzip.open if f.endswith('.gz') else open)(f,'rt')):
        if (r['cell'][0]=='N')==(group=='joint'): D[r['arm'],r['cell'],int(r['seed'])]=(float(r['age']),float(r['share']),float(r['worst10']))
for a in dict.fromkeys(k[0] for k in D):
    if a==ref: continue
    ks=[k for k in D if k[0]==a and (ref,*k[1:]) in D]
    cells=sorted({k[1] for k in ks}); full=[s for s in sorted({k[2] for k in ks}) if all((a,c,s) in D and (ref,c,s) in D for c in cells)]
    if not full: continue
    L={(c,s):math.log(D[a,c,s][0]/D[ref,c,s][0]) for c in cells for s in full}
    m=[st.fmean(L[c,s] for c in cells) for s in full]; mu=st.fmean(m)
    h=t_quantile(.975,len(m)-1)*st.stdev(m)/len(m)**.5 if len(m)>1 else float('nan')
    pc={c:math.exp(st.fmean(L[c,s] for s in full)) for c in cells}; w=max(pc,key=pc.get); b=min(pc,key=pc.get)
    ds=st.fmean(D[a,c,s][1]-D[ref,c,s][1] for c in cells for s in full)*100
    print(f"{a} / {ref}: {math.exp(mu):.3f} [{math.exp(mu-h):.3f}, {math.exp(mu+h):.3f}] n={len(full)}x{len(cells)} worst {w} {pc[w]:.3f} best {b} {pc[b]:.3f} share {ds:+.2f}")
    if len(cells)<9 or '-v' in sys.argv: print('   ',' '.join(f'{c}:{pc[c]:.2f}' for c in cells))
