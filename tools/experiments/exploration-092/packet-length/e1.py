import sys;sys.path.insert(0,'<SCRATCH>')
from run import *
compare(['64-1','128-2'],{'orig':{'ENGINE':'<WORKSPACE>/092-review/.pio/engine/span'},'mine':{}},range(1,3),hours=6)
