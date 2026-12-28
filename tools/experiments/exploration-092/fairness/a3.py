from h import *
C={
'base':{}, 'fade0':{'x_fade':0},'fade2':{'x_fade':2},'fade3':{'x_fade':3},'fade5':{'x_fade':5},
'width1.5':{'x_width':1.5},'thr+1.5':{'x_thr':1.5},'thr+3':{'x_thr':3},'thr-1.5':{'x_thr':-1.5},
'pay16':{'payload':'fixed:16','payload_ceiling':16},'pay64':{'payload':'fixed:64','payload_ceiling':64},
'per60':{'period_mix':'fixed:60'},'per300':{'period_mix':'fixed:300'},'per900':{'period_mix':'fixed:900'},
'per30/600':{'period_mix':'two_class:30:600:0.2'},'per120/1800':{'period_mix':'two_class:120:1800:0.2'},'half60':{'period_mix':'two_class:60:900:0.5'},'per61/907':{'period_mix':'two_class:61:907:0.2'},
'dloss10':{'x_data_loss':.1},'bloss10':{'control_loss':.1},'bothloss10':{'x_data_loss':.1,'control_loss':.1},
'lenper':{'x_len_per':1},
'jam5':{'x_jam':.05},'jam10':{'x_jam':.1},'jam20':{'x_jam':.2},'jam10s':{'x_jam':.1,'x_jam_burst':.1},'jam20s':{'x_jam':.2,'x_jam_burst':.1},'jam10L':{'x_jam':.1,'x_jam_burst':5},
}
T=range(7,21)
cells=sys.argv[1].split(','); names=sys.argv[2].split(',') if len(sys.argv)>2 else list(C)
for c in cells:
  for n in names:
    e=C[n]
    def two(grid,base):
        sc=sorted((gm(ages(c,'calendar',s,range(1,3),{**e,**base,**x})),i) for i,(s,x) in enumerate(grid))[:3]
        return tune(c,'calendar',[grid[i] for _,i in sc],range(1,7),{**e,**base})
    try:
        v9=ages(c,'v9',None,T,e)
        b=two([((r,k,0,w),{}) for r in (1,2,4) for k in (0,1,2) for w in (.5,1)],{})
        cal=ages(c,'calendar',b[1],T,e)
        B={'x_cal':1,'x_sf_exp':.5}
        b2=two([((r,k,0,.5),{'x_sync_s':y}) for r in (2,4,8) for k in (0,1,2) for y in (0,150)],B)
        new=ages(c,'calendar',b2[1],T,{**e,**B,**b2[2]})
        d=lambda r: st.fmean(q["app_delivery_ratio"] for q in r)
        print(f'{c} {n}: v9 {gm(v9):.3f} cal {gm(cal):.3f} new {gm(new):.3f} | v9/cal {ratio(v9,cal)} {b[1]} | v9/new {ratio(v9,new)} {b2[1]} {b2[2]["x_sync_s"]} | deliv {d(v9):.2f} {d(cal):.2f} {d(new):.2f}',flush=True)
    except Exception as x_: print(c,n,'ERR',str(x_)[:200],flush=True)
