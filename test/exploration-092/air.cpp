// Adversarial check of the real AirtimeAccountant. Real time is `t`, the board clock is rate*(t-boot)+offset.
#include <cstdio>
#include <random>
#include <vector>
#include <algorithm>
#include "common/radio/airtime_accountant.h"
using namespace adaptive_lora; using regulatory::AccessRule; using regulatory::AccessRules;
struct P { double s, e; };
static double worst(const std::vector<P>& p, double W) {
  std::vector<double> pre(p.size()+1,0); for (size_t i=0;i<p.size();++i) pre[i+1]=pre[i]+p[i].e-p[i].s;
  auto acc=[&](double x){ size_t lo=std::upper_bound(p.begin(),p.end(),x,[](double v,const P&q){return v<q.s;})-p.begin();
    if(!lo) return 0.0; return pre[lo-1]+std::min(x,p[lo-1].e)-p[lo-1].s; };
  double m=0; for (auto&q:p) for(double a:{q.s,q.e,q.s-W,q.e-W}) m=std::max(m,acc(a+W)-acc(a)); return m;
}
struct Cfg { AccessRules r; uint32_t burst, reserve, minAir, maxAir; };
enum Strat { GREEDY, SAVE, RANDOM };
// rfFull: the whole charge counts as RF (contract of the class). Else only the nominal airtime is on air.
static double run(Cfg c, double W, double ppm, uint64_t offset, bool offsetClock, Strat st, unsigned resetsPct, bool rfFull, uint64_t seed,
                  double hours, const Cfg* other=nullptr, unsigned* n=nullptr) {
  std::mt19937_64 g(seed); std::vector<P> v; const double rate=1+ppm*1e-6; double t=0, boot=0; const Cfg* k=&c;
  AirtimeAccountant a; auto local=[&](double x){ return uint64_t((x-boot)*rate)+(offsetClock?offset:0); };
  a.configure(k->r, local(0), k->burst); const double end=hours*3.6e9; double save=0;
  while (t<end) {
    uint32_t air = st==RANDOM ? k->minAir+g()%(k->maxAir-k->minAir+1) : (g()%4? k->maxAir : k->minAir);
    const uint32_t charge=air+k->reserve;
    if (t<save) { t=save; }
    uint64_t now=local(t);
    if (!a.admit(now,charge)) {  // jump to the first admissible instant: gallop then bisect
      double step=1000, lo=t; double hi=t+step;
      while (a.availableUs(local(hi))<charge && step<1e11) { lo=hi; step*=2; hi+=step; }
      while (hi-lo>1) { double m=(lo+hi)/2; (a.availableUs(local(m))>=charge?hi:lo)=m; }
      t=hi+1; if(!a.admit(local(t),charge)) { t+=2e6; continue; }
    }
    unsigned o=g()%20; double rf = rfFull? charge : air;
    if (o==0) { a.refund(); t+=1; continue; }
    if (o==1) { v.push_back({t,t+rf}); t+=charge/rate+2; a.deferCompletion(local(t)); t+=2; }   // uncertain, keeps the charge
    else if (rfFull) { v.push_back({t,t+rf}); a.settle(local(t+rf),charge); t+=rf+1; }
    else { v.push_back({t,t+air}); a.settle(local(t+air), std::max<uint32_t>(air,uint32_t(std::min<double>(air*rate,charge)))); t+=air+1; }
    if (st==RANDOM) t+=g()%20000000;
    if (st==SAVE && g()%30==0) save=t+W*0.11;
    if (g()%1000<resetsPct*10) { // reset, sometimes while the last packet is still on air
      boot = g()%2 ? v.back().s+(v.back().e-v.back().s)*0.5 : t; if (other && g()%2) k = k==&c? other:&c;
      a.configure(k->r, local(std::max(t,boot)), k->burst); }
  }
  if(n)*n=v.size(); return worst(v,W);
}
int main(){
  const double H=3.6e9; AccessRules one{{3600000000ull,36000000},{}}, half{{3600000000ull,18000000},{}};
  auto beacon=uint32_t(1167872+0); // replaced below by the real value
  beacon=1168*1000; Cfg gw{one,beacon+2000000,2000000,615424,beacon}, cl{one,868000+2000000,2000000,130000,868000}, hw{half,beacon+2000000,2000000,615424,beacon};
  Cfg cl7{one,600000+2000000,2000000,100000,600000};
  Cfg raw{one,3168000,0,20000,3168000};
  struct {const char*n;Cfg c;double L;} cs[]={{"gateway 1%",gw,36e6},{"client 1%",cl,36e6},{"gateway 0.5%",hw,18e6},{"no reserve 1%",raw,36e6}};
  for(auto&x:cs) for(double ppm:{-100.,0.,100.,300.}) for(bool full:{true,false}) { double m=0; unsigned n=0,tot=0;
    for(int st=0;st<3;++st) for(unsigned rp:{0u,1u,10u}) for(uint64_t s=0;s<4;++s) for(uint64_t off:{0ull,(1ull<<32)-7200000000ull%(1ull<<32),(1ull<<32)*1000-5000000000ull}) {
      m=std::max(m,run(x.c,H,ppm,off,true,Strat(st),rp,full,s,30,nullptr,&n)); tot+=n; }
    printf("%-14s ppm=%4.0f rf=%-7s packets=%7u worst=%.6f s limit=%.0f s %s\n",x.n,ppm,full?"charge":"nominal",tot,m/1e6,x.L/1e6,m>x.L?"EXCEEDED":"ok"); }
  for(bool full:{true,false}) { double m=0; for(uint64_t s=0;s<200;++s) m=std::max(m,run(gw,H,100,0,false,SAVE,10,full,s,30,&cl7));
    printf("role change gateway<->client rf=%s worst=%.6f s\n",full?"charge":"nominal",m/1e6); }
  // rolling account: 2.8 s in 20 s, no such profile ships
  Cfg roll{{{},{20000000,2800000}},3168000,0,100000,2800000};
  for(double ppm:{0.,100.}) { double m=0; for(uint64_t s=0;s<300;++s) m=std::max(m,run(roll,20e6,ppm,0,false,GREEDY,0,true,s,1)); printf("rolling 2.8 s/20 s ppm=%.0f worst=%.6f s excess=%.3f us %s\n",ppm,m/1e6,m-2.8e6,m>2.8e6?"EXCEEDED":"ok"); }
  // directed: a packet ends at the end of a bucket, the next starts 64 buckets later, clock 100 ppm fast
  { AirtimeAccountant a; Cfg c=roll; a.configure(c.r,0,c.burst); const uint64_t b=312500; uint64_t now=65*b+b-2800000%b; now=100*b-2800000; 
    bool x=a.admit(now,2800000); a.settle(100*b-1,2800000); uint64_t n2=100*b-1; while(!a.admit(n2,2800000)) ++n2; 
    printf("directed rolling: first ok=%d, gap between end and next start %llu us local (window 20000000)\n",x,(unsigned long long)(n2-(100*b-1))); }
  // continuous time through 49.7 days in us*1000 and far beyond without configure
  { AirtimeAccountant a; a.configure(one,0,3168000); uint64_t t=(1ull<<32)*1000-10; printf("avail around 2^32 ms: %llu, at 2^63 us: %llu\n",(unsigned long long)a.availableUs(t+20),(unsigned long long)a.availableUs(1ull<<63)); }
}
