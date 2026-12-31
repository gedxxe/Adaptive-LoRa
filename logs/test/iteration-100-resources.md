# Iteration 100: memory, stack and planner cost

2026-12-31, commit `fda95d13`. Evidence: a compiler result for the memory, a static analysis for the stack, and instructions counted on a host processor for the planner. Processor time, stack margin and heap on a board: NOT MEASURED.

## Memory

```sh
pio run -e heltec_wifi_lora_32_V3_secure
```

RAM 66,768 of 327,680 B. Flash 497,648 of 3,342,336 B.

## Stack of the main loop

For each function the analysis adds its own frame and the deepest path of direct calls below it. It does not follow calls through a pointer, it cuts recursion, and it leaves out interrupts. So the value is neither an upper nor a lower bound: these calls can add to it, and the deepest static path may never run. The measured margin on a board decides. The stack of the loop task has 8,192 B.

```sh
python stack.py .pio/build/heltec_wifi_lora_32_V3_secure/firmware.elf xtensa-esp32s3-elf-objdump 'FirmwareRuntime::(loop|setup|status)\(\)$' 'MulticlientLink::(gateway|receiveBeacon|launchData)\('
```

GNU objdump 2.43.1 (esp-14.2.0_20260121).

| Function | Deepest static path, B |
|---|---|
| `FirmwareRuntime::status` | 3,296 |
| `FirmwareRuntime::setup` | 3,408 |
| `FirmwareRuntime::loop` | 5,696 |
| `MulticlientLink::gateway` | 5,296 |
| `MulticlientLink::receiveBeacon` | 2,800 |
| `MulticlientLink::launchData` | 2,768 |

The path of `loop()`, with the frame of each function in bytes:

```text
352 adaptive_lora::FirmwareRuntime::loop() indirect=6
48 adaptive_lora::MulticlientLink::update(unsigned long long, adaptive_lora::RadioEvent const&, bool) indirect=1
304 adaptive_lora::MulticlientLink::gateway(unsigned long long, adaptive_lora::RadioEvent const&) indirect=8
80 adaptive_lora::MulticlientLink::prepareBeacon(unsigned long long) indirect=5
3760 adaptive_lora::MulticlientLink::selectRoster(adaptive_lora::BeaconIdentity) indirect=28
512 adaptive_lora::beacon_frame::v10::validCalendar(adaptive_lora::beacon_frame::v10::Beacon const&) indirect=3
448 adaptive_lora::beacon_frame::v10::valid(adaptive_lora::beacon_frame::v10::Beacon const&) indirect=5
64 adaptive_lora::beacon_frame::v10::(anonymous namespace)::forEachSlot<adaptive_lora::beacon_frame::v10::valid(a indirect=0
32 _ZN13adaptive_lora12beacon_frame3v1011tableSlotUsERKNS0_5EntryEh$isra$0 indirect=0
32 _ZN13adaptive_lora12beacon_frame6slotUsERKNS0_5EntryE$isra$0 indirect=0
32 adaptive_lora::multiclient::airAtSf(unsigned int, unsigned char) indirect=0
32 adaptive_lora::lora::bandwidthDivisor(adaptive_lora::lora::Bandwidth) indirect=0
```

## Instructions of the planner

One table for 128 Clients. "With list" is the table of Adaptive Mode with its compact list, "without" the plain table that the Gateway uses after a search over 400 ms. The states are random and not taken from a network. From the most expensive random state a search changes some Clients at a time and keeps a change that costs more. The counts are instructions of an Arm host processor, from `proc_pid_rusage` of macOS, compiled by Apple clang 21.0.0 with `-Os`. The ESP32-S3 has another instruction set, so they give an order of magnitude and no time.

```sh
c++ -std=c++17 -Os -DADAPTIVE_LORA_NATIVE_TEST=1 -Isrc -Iinclude -Itest/support/platform planner_cost.cpp -o planner_cost
./planner_cost SEED 10000 10000
```

Millions of instructions, seeds 1 to 4, 10,000 random states and 10,000 steps of the search each:

| Seed | With list | Mean, random | Worst, random | Worst, search |
|---|---|---|---|---|
| 1 | no | 1.72 | 5.37 | 11.60 |
| 1 | yes | 3.84 | 16.78 | 47.00 |
| 2 | no | 1.73 | 4.83 | 6.82 |
| 2 | yes | 3.90 | 17.83 | 27.70 |
| 3 | no | 1.74 | 5.29 | 8.60 |
| 3 | yes | 3.90 | 16.68 | 37.46 |
| 4 | no | 1.73 | 5.03 | 10.74 |
| 4 | yes | 3.89 | 16.09 | 36.26 |

The search does not repeat from its seed, because it keeps a change when the counted cost is higher and this count has noise. A second reader ran the same program again: 50.67 and 51.08 with the list for seeds 1 and 3, 13.84 and 12.39 without. The largest count of both runs is 51.08 million instructions. The mean and the worst random state agree within 2 %. A costlier state can exist.

## Programs

`stack.py`:

```python
"""Static stack depth over the ELF: entry frame of each function plus its deepest direct callee.
Indirect calls (callx8) are not followed; recursion is cut. Usage: stack.py ELF OBJDUMP ROOT..."""
import re,subprocess,sys
sys.setrecursionlimit(20000)
elf,od,roots=sys.argv[1],sys.argv[2],sys.argv[3:]
F={};C={};I={};cur=None
p=subprocess.Popen([od,'-d','-C','--no-show-raw-insn',elf],stdout=subprocess.PIPE,text=True,errors='replace')
h=re.compile(r'^([0-9a-f]{8}) <(.*)>:$');e=re.compile(r'\tentry\ta1, (0x[0-9a-f]+|\d+)');c=re.compile(r'\t(?:call(?:0|4|8|12)|j)\t([0-9a-f]+) <(.*?)>$')
A={}
for l in p.stdout:
    m=h.match(l)
    if m: cur=m[1].lstrip('0');A[cur]=m[2];F.setdefault(cur,0);C.setdefault(cur,set());I.setdefault(cur,0);continue
    if cur is None: continue
    m=e.search(l)
    if m: F[cur]=int(m[1],0)
    m=c.search(l.rstrip())
    if m and '+0x' not in m[2]: C[cur].add(m[1])
    if 'callx' in l: I[cur]+=1
memo={}
def d(a,st):
    if a in memo: return memo[a]
    if a in st or a not in F: return (0,())
    st=st|{a};b=(0,())
    for x in C[a]:
        r=d(x,st)
        if r[0]>b[0]: b=r
    memo[a]=(F[a]+b[0],(a,)+b[1]);return memo[a]
for r in roots:
    for a,n in A.items():
        if re.search(r,n):
            v=d(a,frozenset())
            print(v[0],n[:90])
            for x in v[1]: print('    ',F[x],A[x][:110],'indirect=%d'%I[x])
```

`planner_cost.cpp`:

```cpp
// Planner cost for 128 Clients over random and hill-climbed states. Host instructions, not ESP32-S3 time. Arguments: seed, random states, climbing steps.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#include <libproc.h>
#include <unistd.h>
#include "common/protocol/span_schedule.h"
using namespace adaptive_lora; namespace ss=span_schedule; namespace ds=demand_schedule;
static uint64_t ins(){ rusage_info_current r; proc_pid_rusage(getpid(),RUSAGE_INFO_CURRENT,(rusage_info_t*)&r); return r.ri_instructions; }
struct State{ ds::Client c[128]; uint32_t sent[128]; uint8_t sf[128]; bool back[128]; uint32_t gapBase; uint32_t rest[4]; uint8_t m,o,e; };
static std::mt19937 g; static uint32_t U(uint32_t n){return g()%n;}
static const uint32_t F=100000;
static void one(State&s,int p,int style){
  auto&c=s.c[p]; c=ds::Client(); s.sf[p]=7+U(4); s.back[p]=U(style==2?1:3)==0; s.sent[p]=F-U(60);
  float per=style==0?1+U(200):style==1?2+U(12):style==2?4:1+U(40); c.rate=1/per; c.flags=ds::Client::kAnswer|ds::Client::kSample;
  int k=U(4); if(k<2){c.flags|=ds::Client::kKnownDue|ds::Client::kPeriod; c.nextDue=F-10+U(40);} else if(k==2) c.flags|=ds::Client::kIrregular;
  c.lastPoll=F-U(40); c.lastAnswer=F-U(60); c.lastSample=F-U(80); c.lastDue=c.nextDue-uint32_t(per); c.unanswered=U(5)?0:U(20); c.missed=c.unanswered?U(6):0; c.duePolls=c.unanswered/2; c.record=U(1000); c.lastTurn=1000-U(18);
}
static State make(){ State s; int style=U(4); for(int p=0;p<128;p++) one(s,p,style); static const uint32_t gb[]={0,2,9,18,32}; s.gapBase=gb[U(5)]; static const uint32_t rr[][4]={{1,1,1,1},{1,2,3,5},{3,5,9,16}}; auto&r=rr[U(3)]; for(int i=0;i<4;i++)s.rest[i]=r[i]; s.m=U(217);s.o=U(32);s.e=U(7); return s;}
static ss::Table table;
static uint64_t cost(State&s,bool list,double*us=nullptr){
  auto rate=[&](uint8_t p){return s.sf[p];}; auto rest=[&](uint8_t sf){return s.rest[sf-7];}; auto back=[&](uint8_t p){return s.back[p];};
  auto gap=[&](uint32_t air)->uint32_t{ return s.gapBase? std::max<uint32_t>(1,uint32_t(uint64_t(s.gapBase)*air/1300000)):1; };
  ss::Rules r; if(!list) r.group=0; 
  ss::Builder b(s.c,s.sent,128,32,true,rate,rest,back,gap,r);
  auto a=ins(); b.build(table,F,1001,{s.m,s.o,s.e,3}); return ins()-a; }
int main(int n,char**v){ if(n<4) return 2; g.seed(atoi(v[1])); const int states=atoi(v[2]),steps=atoi(v[3]);
 for(bool list:{true,false}){ uint64_t w=0,sum=0; State best;
  for(int k=0;k<states;k++){State s=make();auto c=cost(s,list);sum+=c;if(c>w)w=c,best=s;}
  auto rnd=w;
  for(int k=0;k<steps;k++){State s=best; int q=1+U(12); while(q--) one(s,U(128),U(4)); if(!U(4)){s.m=U(217);s.o=U(32);s.e=U(7);} if(!U(8)){State z=make();s.gapBase=z.gapBase;} auto c=cost(s,list); if(c>w)w=c,best=s;}
  printf("seed=%s list=%d states=%d mean=%.2fM worst=%.2fM steps=%d climbed=%.2fM\n",v[1],list,states,sum/1e6/states,rnd/1e6,steps,w/1e6);
 }}
```
