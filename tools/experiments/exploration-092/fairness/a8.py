import h
from h import *
h.ENG=E='<SCRATCH>/bin/y'
T=range(1,21)
def ag(c,s,e): return ages(c,'calendar',s,T,e,E)
print('hold only (guard 0), study calendar at its frozen setting')
for c in ('16-2-loss','64-1-loss','64-2-loss','128-2-loss','128-none-loss'):
    f=frozen(c,'calendar'); b=ag(c,f,{})
    print(c,f,*(f'hold {H}: {ratio(ag(c,f,{"x_anchor_s":H}),b)}' for H in (90,150,300,900)),flush=True)
print('steps of the improved calendar, guard 0, relative to study calendar')
for c in ('16-1','16-none','64-1','128-1','128-none'):
    f=frozen(c,'calendar'); b=ag(c,f,{}); w=(2,0,0,.5)
    V={'7.5s frame, one slot per Client per frame, 460 ms tail kept, no SF weight':{'x_cal':1,'x_multi':0,'x_tail_us':460000,'x_sync_s':60},
       '+ tail only before a sync':{'x_cal':1,'x_multi':0,'x_sync_s':60},'+ several slots':{'x_cal':1,'x_sync_s':60},'+ SF weight':{'x_cal':1,'x_sync_s':60,'x_sf_exp':.5}}
    print(c,*(f'\n    {k}: {ratio(ag(c,w,e),b)}' for k,e in V.items()),flush=True)
