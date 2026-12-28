from h import *
for r in (2,3,7,15):
    for k in (0,1): print(r,k,'%.4f'%gm(ages('64-1','calendar',(r,k,0,0),range(1,11),{'fixed_phase':1})))
