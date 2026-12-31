import sys,os,csv,subprocess,tempfile,math,statistics as st
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent)); from run import *; from tools.experiments.stats import t_quantile
if os.environ.get('D1L')!='1': os.environ['D1L']='1'; os.execvp('lockf',['lockf','-k','/tmp/heavy1.lock',sys.executable,*sys.argv])
N={'96, 60/300':(96,60,300),'64, 30/300':(64,30,300),'64, 45/300':(64,45,300)}
A={'drain off':{'drain':0},'drain (stock)':{},'fix_err293':{'fix_err293':1}}
eng=str(Path(__file__).parent/'bin/huntq'); D={}
for n,(c,a,b) in N.items():
  for s in range(904001,904001+int(sys.argv[1])):
    for k,x in A.items():
      o=v9_study.CELLS['64-1']|p7.RULE|{'clients':c,'period_mix':f'two_class:{a}:{b}:0.5','control_loss':.1,'data_loss':.1,'hours':24,'queue_depth':8,'count_refused':1,'newest_first':1,'hold_newest':1,'frame_format':'v10','rescue':3,'drain':1}|x
      with tempfile.TemporaryDirectory(prefix='d1-') as d:
        f=Path(d)/'s'; f.write_text(v.scenario_text(o))
        r=subprocess.run([eng,'--scenario',f,'--sf-policy','OUTER_LOOP','--access','ADAPTIVE','--seed',str(s),'--out',d],capture_output=True,text=True); assert not r.returncode,r.stderr
        cl=engine_csv(Path(d)/'power_clients.csv'); q={l.split()[0]:float(l.split()[1]) for l in r.stderr.splitlines()}
      g=lambda p:st.fmean(float(y['powered_age_s'])/float(y['period_s']) for y in cl if float(y['period_s'])==p)
      D[n,k,s]=(g(a),g(b),100*q.get('q.fast.over1',0)/q['q.fast.n'],100*q.get('q.fast.full',0)/q['q.fast.n'],100*q.get('q.slow.over1',0)/q['q.slow.n'])
S=range(904001,904001+int(sys.argv[1]))
for n in N:
  for k in A:
    out=[]
    for i in (0,1):
      L=[math.log(D[n,k,s][i]/D[n,'drain off',s][i]) for s in S]; m=st.fmean(L); h=t_quantile(.975,len(L)-1)*st.stdev(L)/len(L)**.5 if k!='drain off' else 0
      out.append(f'{math.exp(m):.3f} [{math.exp(m-h):.3f}, {math.exp(m+h):.3f}]')
    print(n,'|',k,'| fast',out[0],'| slow (neighbours)',out[1],'| fast >1 waiting %.1f %% full %.1f %% | slow >1 %.1f %%'%tuple(st.fmean(D[n,k,s][i] for s in S) for i in (2,3,4)),flush=True)
