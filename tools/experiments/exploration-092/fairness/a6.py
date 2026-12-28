import h
from h import *
h.ENG=E='<SCRATCH>/bin/y'
def ag(c,a,s,seeds,e=None): return ages(c,a,s,seeds,e,E)
P=range(1,11);T=range(11,21)
O='<WORKSPACE>/092-review/.pio/engine/span'
def G(hold): return {'x_anchor_s':hold,'x_guard_us':round(200*hold)}
def pick(c,grid):
    sc=sorted((gm(ag(c,'calendar',s,range(1,4),e)),i) for i,(s,e) in enumerate(grid))[:4]
    sc=sorted((gm(ag(c,'calendar',grid[i][0],P,grid[i][1])),i) for _,i in sc)
    return grid[sc[0][1]]
for c in sys.argv[1].split(','):
    f=frozen(c,'calendar')
    v9=ag(c,'v9',None,T); cal=ag(c,'calendar',f,T)
    assert cal[0]==run(c,'calendar',f,T[0],None,O)
    steps=(0,1) if 'drift' not in c else (2,3)
    st_=sorted({f[1],*steps})
    a=pick(c,[((2,k,0,w),G(3600)) for k in st_ for w in (0,.5,1)])
    b=pick(c,[((2,k,0,w),G(H)) for k in st_ for w in (.5,1) for H in (90,150,240,480,900,1800)])
    B={'x_cal':1,'x_sf_exp':.5}
    cc=pick(c,[((n,k,0,.5),{**G(H),**B,'x_sync_s':y}) for k in st_ for n in (2,4) for H in (90,150,240,480) for y in (0,60)])
    rc=ag(c,'calendar',cc[0],T,cc[1])
    ra=ag(c,'calendar',a[0],T,a[1]); rb=ag(c,'calendar',b[0],T,b[1])
    print(f'{c}: v9 {gm(v9):.4f} study {gm(cal):.4f} a {gm(ra):.4f} {a[0]} b {gm(rb):.4f} {b[0]} hold {b[1]["x_anchor_s"]} c {gm(rc):.4f} {cc[0]} hold {cc[1]["x_anchor_s"]} sync {cc[1]["x_sync_s"]} | v9/c {ratio(v9,rc)} | v9/study {ratio(v9,cal)} | v9/a {ratio(v9,ra)} | v9/b {ratio(v9,rb)} | b/study {ratio(rb,cal)}',flush=True)
