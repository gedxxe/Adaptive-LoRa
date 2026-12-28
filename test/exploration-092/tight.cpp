#include <cstdio>
#include <vector>
#include <algorithm>
#include "common/radio/airtime_accountant.h"
using namespace adaptive_lora;
// Full bucket, one long packet, then the smallest packets as early as the class admits them. RF = charge.
int main(){ for(double ppm:{-100.,0.,100.,200.}) for(unsigned small:{20u,1000u,50000u}) { const double rate=1+ppm*1e-6;
  AirtimeAccountant a; a.configure({{3600000000ull,36000000},{}},0,3168000); auto L=[&](double t){return uint64_t(t*rate);};
  double t=8e8; std::vector<std::pair<double,double>> p; const double t0=t; if(!a.admit(L(t),3168000)) return 1; p.push_back({t,t+3168000}); a.settle(L(t+3168000),3168000); t+=3168001;
  while(t<t0+3.6e9+4e6){ if(a.admit(L(t),small)){p.push_back({t,t+small}); a.settle(L(t+small),small); t+=small;} else { double lo=t,hi=t+small*120.0+10; while(hi-lo>.5){double m=(lo+hi)/2;(a.availableUs(L(m))>=small?hi:lo)=m;} t=hi; } }
  double s=0; for(auto&q:p) s+=std::max(0.0,std::min(q.second,t0+3.6e9)-q.first>0?std::min(q.second,t0+3.6e9)-q.first:0.0);
  printf("ppm=%4.0f small=%5u us airtime in one real hour=%.1f us, limit-airtime=%.1f us\n",ppm,small,s,36e6-s); } }
