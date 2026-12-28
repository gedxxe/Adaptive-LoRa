import sys;sys.path.insert(0,'<SCRATCH>')
from run import *
import time
t=time.time()
S=range(1,9)
compare(['64-05','128-05','16-05','128-05'],{'base':{},'pause':{'C1_PAUSE':1},'per':{'C1_PER':1}},S)
compare(['128-07'],{'base':{},'per':{'C1_PER':1}},S)
print('queue')
compare(['64-1-queue8','128-2-queue8','64-05-queue8'],{'base':{},'turn':{'C1_TURN':1},'pause':{'C1_PAUSE':1}},S)
print('pace')
compare(['16-2','64-2','128-5','64-2-loss','128-2-weak'],{'base':{},'pace':{'C1_PACE':1}},S)
print(time.time()-t)
