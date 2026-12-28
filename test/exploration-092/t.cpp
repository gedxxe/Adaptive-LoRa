#include <cstdio>
#include "common/protocol/beacon_frame.h"
using namespace adaptive_lora; namespace bf=beacon_frame;
int main(){ double b=multiclient::airAtSf(237,9)/1e6, c=bf::dataAir(32,10)/1e6; double rg=(36-b-2)/(3600*1.0001), rc=(36-c-2)/(3600*1.0001);
 printf("beacon %.6f r=%.5f%% wait %.1f s; client r=%.5f%%\n",b,rg*100,(b+2)/rg,rc*100); for(int sf=7;sf<11;++sf) printf("SF%d air %.6f wait %.1f s\n",sf,bf::dataAir(32,sf)/1e6,(bf::dataAir(32,sf)/1e6+2)/rc); }
