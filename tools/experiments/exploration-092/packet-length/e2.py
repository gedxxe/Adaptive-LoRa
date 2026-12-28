import sys;sys.path.insert(0,'<SCRATCH>')
from run import *
import time
t=time.time()
W=['128-2','64-2-weak']
compare(W,{'base':{},'pace':{'C1_PACE':1},'len':{'C1_LEN':1},'snr1':{'C1_SNR':1},'snr2':{'C1_SNR':2}},range(1,5),hours=12)
print(time.time()-t)
