import sys;sys.path.insert(0,'<SCRATCH>')
from run import *
S=range(1,21)
cells=['64-05','64-07','64-1','64-2','128-05','128-07','128-1','128-2','128-none','16-07-weak','64-1-weak','64-2-weak','128-07-weak','128-2-weak','128-none-weak','128-2-loss','128-none-loss','64-2-outage','128-2-log']
V={'v9':('v9',{}),'half':('v9',{'C1_LEN':.5}),'full':('v9',{'C1_LEN':1}),'cal':('calendar',{}),'calfull':('calendar',{'C1_LEN':1})}
with ThreadPoolExecutor(2) as pool:
    for c in cells:
        f={(n,s):pool.submit(sim,c,a,s,k,{},24) for n,(a,k) in V.items() for s in S}
        g={n:[math.log(f[n,s].result()) for s in S] for n in V}
        def r(a,b):
            d=[x-y for x,y in zip(g[a],g[b])];h=2.093*st.stdev(d)/len(d)**.5;m=st.mean(d);return f"{math.exp(m):.3f} [{math.exp(m-h):.3f},{math.exp(m+h):.3f}]"
        print(c,'v9/cal',r('v9','cal'),'half/cal',r('half','cal'),'full/cal',r('full','calfull'),'full/v9',r('full','v9'),flush=True)
