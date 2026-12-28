from h import *
import json
P=range(1,11);T=range(11,21)
for c in ('64-1','128-1','64-2','128-2','64-none','128-none','16-1','16-none','64-07','128-07','64-05','128-05'):
    v9=ages(c,'v9',None,T); cal=ages(c,'calendar',frozen(c,'calendar'),T)
    out=f'{c}: v9 {gm(v9):.4f} cal {gm(cal):.4f} | v9/cal {ratio(v9,cal)}'
    for g in (0,48000):
        base={'x_cal':1,'x_sf_exp':.5,'x_guard_us':g,'x_anchor_s':240 if g else 3600}
        n=2; best=tune(c,'calendar',[((2,0,0,w),{'x_sync_s':y}) for w in (.25,.5,.65) for y in (0,60,150)],range(1,4),base)
        best=tune(c,'calendar',[(best[1],best[2])]+[((r,k,0,best[1][3]),best[2]) for r,k in ((1,0),(4,0),(2,1),(4,1))],P,base)
        r=ages(c,'calendar',best[1],T,{**base,**best[2]})
        out+=f'\n    guard {g//1000}: {best[1]} {best[2]} age {gm(r):.4f} deliv {st.fmean(q["app_delivery_ratio"] for q in r):.3f} ctx {st.fmean(q["client_tx_s_per_h_mean"] for q in r):.1f} | v9/newcal {ratio(v9,r)} newcal/cal {ratio(r,cal)}'
    print(out,flush=True)
