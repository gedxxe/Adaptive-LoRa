from h import *
# sampling on a grid of the installer's choice; ALOHA with carrier sense
T=range(1,21)
for c in ('16-1','64-1','128-1','64-none','128-none'):
    v9=ages(c,'v9',None,T); vs=ages(c,'v9',None,T,{'x_stagger':1})
    ph=tune(c,'calendar',[((r,k,0,0),{'fixed_phase':1}) for r in (2,3,7) for k in (0,1)],range(1,5))
    p=ages(c,'calendar',ph[1],T,ph[2])
    ps=ages(c,'calendar',ph[1],T,{**ph[2],'x_stagger':1})
    print(f'{c}: v9 {gm(v9):.4f} v9 spread {gm(vs):.4f} | known {gm(p):.4f} known+spread {gm(ps):.4f} | v9/known {ratio(v9,p)} v9/known+spread {ratio(v9,ps)} both spread {ratio(vs,ps)}',flush=True)
    f=frozen(c,'aloha'); a=ages(c,'aloha',f,T)
    for h in (.5,1):
        g=[((s,d,n,q,0),{}) for s in (8,9) for d in (0,5) for n in (2,4) for q in (5,20,60)]
        b=tune(c,'aloha',g,range(1,3),{'x_csma':h}); r=ages(c,'aloha',b[1],T,{'x_csma':h})
        print(f'   aloha {gm(a):.4f} csma hears {h}: {gm(r):.4f} {b[1]} v9/csma {ratio(v9,r)}',flush=True)
