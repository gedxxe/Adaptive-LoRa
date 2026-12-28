import sys;sys.path.insert(0,'<SCRATCH>')
from run import *
import time
t=time.time()
S=range(1,21)
def cmp2(cells,variants,hours=24,opts={}):
    with ThreadPoolExecutor(2) as pool:
        for c in cells:
            f={(n,s):pool.submit(sim,c,arm,s,k,{**opts,**o},hours) for n,(arm,k,o) in variants.items() for s in S}
            g={n:[math.log(f[n,s].result()) for s in S] for n in variants}; base=list(variants)[0]; out=[]
            for n in variants:
                d=[a-b for a,b in zip(g[n],g[base])]
                out.append(f"{n}={math.exp(st.mean(g[n])):.4f}"+("" if n==base else f" ({math.exp(st.mean(d)):.4f}±{1.96*st.stdev(d)/len(d)**.5:.4f})"))
            print(c,*out,flush=True)
L={'C1_LEN':1}
print('len, noise')
cmp2(['64-1','128-2','64-1-weak','64-2-weak','128-07-weak','128-2-weak','128-none-weak','64-2-loss','128-2-loss','64-2-drift','128-07','128-05'],
 {'v9':('v9',{},{}),'len':('v9',L,{}),'noise2':('v9',{'C1_SNR':2},{}),'cal':('calendar',{},{}),'callen':('calendar',L,{})})
print('min frames',time.time()-t)
cmp2(['64-05-poisson','64-1-poisson','64-2-poisson','128-07-poisson','128-2-poisson','128-none-poisson','16-2-poisson'],
 {'v9':('v9',{},{}),**{f'min{m}':('v9',{},{'v9_frames_min':m}) for m in (4,6,8,12,16,24)}})
print('start',time.time()-t)
cmp2(['64-05','128-05','128-07','128-1'],{'v9':('v9',{},{}),'per':('v9',{'C1_PER':1},{})},hours=2,opts={'warmup_fraction':0})
print(time.time()-t)
