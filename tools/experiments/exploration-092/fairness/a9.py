from h import *
T=range(1,21)
for c in ('64-1','128-1'):
  for n,e in {'dloss10':{'x_data_loss':.1},'jam10':{'x_jam':.1},'half60@none':{'period_mix':'two_class:60:900:0.5','profile':'US_FCC_15_249','model_duty_ppm':None},'per60@none':{'period_mix':'fixed:60','profile':'US_FCC_15_249','model_duty_ppm':None}}.items():
    a=ages(c,'v9',None,T,e); b=ages(c,'v9',None,T,{**e,'v8_outer_loop':0}); f=ages(c,'calendar',(2,0,0,.5),T,e)
    print(c,n,'v9 %.3f no-loop %.3f cal %.3f'%(gm(a),gm(b),gm(f)),'noloop/v9',ratio(b,a),'v9/cal',ratio(a,f),flush=True)
