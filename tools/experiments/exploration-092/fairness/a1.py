from h import *
import time
t=time.time()
O='<WORKSPACE>/092-review/.pio/engine/span'
for c,a in (('64-1','v9'),('64-1','calendar'),('128-1','aloha'),('128-1','slotted')):
    x=ages(c,a,frozen(c,a),range(1,3)); y=ages(c,a,frozen(c,a),range(1,3),engine=O); print(c,a,x==y,gm(x))
print(time.time()-t)
S=range(1,5)
for c in ('64-1','128-1','64-none','128-none','16-1'):
    print(c,'v9 %.4f cal %.4f'%(gm(ages(c,'v9',None,S)),gm(ages(c,'calendar',frozen(c,'calendar'),S))))
    for w,se,g in itertools.product((.5,1),(0,.5),(0,48000)):
        r=ages(c,'calendar',(2,0,0,w),S,{'x_cal':1,'x_sf_exp':se,'x_guard_us':g,'x_anchor_s':3600 if not g else 240}); print('   w',w,'sf',se,'guard',g,'%.4f'%gm(r),'%.3f'%st.fmean(q['app_delivery_ratio'] for q in r))
print(time.time()-t)
