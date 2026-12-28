// SPDX-License-Identifier: GPL-2.0-or-later
// Simulator only. No physical telemetry device is opened.
#include "../mk3src/radio/src/gui/colorlcd/loz/loz_msp.h"
#include "../mk3src/radio/src/gui/colorlcd/loz/loz_link.h"
#include "flight_sim.h"
#include <atomic>
namespace loz {
namespace {
std::atomic<int> choice{0},step{-2},pendingAux[12]{};
std::atomic<bool> paused{false};
int current=-1;uint32_t last=0;
test::FC controller;
void big(uint8_t* a,int i,int v){a[i]=v>>8;a[i+1]=v;}
void big32(uint8_t* a,int i,int v){big(a,i,v>>16);big(a,i+2,v);}
void packet(uint8_t type,const uint8_t* data,int n,uint32_t now){
  uint8_t p[64]={0xea,uint8_t(n+2),type};
  memcpy(p+3,data,n);
  p[n+3]=test::check(p+2,n+1);
  airInbox.accept(p,n+4,now);
}
}
int mockPowerStep(){return step.exchange(-2);}
bool mockOnline(){return choice.load()>0;}
int mockSession(){return choice.load();}
void mockSelect(int api){choice=api;paused=false;}
bool mockPause(bool value){paused=value;return value;}
bool mockPaused(){return paused.load();}
void mockAux(int ch,int us){
  // 1-based AUX; -1 cycles LOW -> MID -> HIGH. Runs inside the desktop model only.
  if(ch>=1&&ch<=12&&(us==-1||(us>=850&&us<=2150)))pendingAux[ch-1]=us;
}
void mockPower(int value){step=value;}
void mockAir(uint32_t now){
  int sim=choice.load();
  if(sim!=current){current=sim;controller.reset(sim);last=now-120;replies.drain();airInbox.drain();}
  if(!sim||paused||now-last<10)return;
  auto& rc=controller.state[105];
  for(int i=0;i<12;++i){
    int pulse=pendingAux[i].exchange(0);
    if(!pulse||rc.size()<unsigned(10+i*2))continue;
    int previous=u16(rc.data()+8+2*i);
    if(pulse==-1)pulse=previous<1300?1500:previous<1700?2000:1000;
    test::w(rc,8+2*i,pulse);
  }
  last=now;
  uint8_t link[]={61,66,99,10,0,6,3,97,64,8};packet(0x14,link,sizeof(link),now);
  uint8_t battery[]={0,242,0,11,0,0,84,94};packet(8,battery,sizeof(battery),now);
  uint8_t gps[15]={};big32(gps,0,311234567);big32(gps,4,1211234567);
  big(gps,8,12);big(gps,10,11730);big(gps,12,1118);gps[14]=19;packet(2,gps,15,now);
  uint8_t a[6]={};big(a,0,-401);big(a,2,907);big(a,4,20420);packet(0x1e,a,6,now);
  uint8_t h[4]={};big(h,0,10005);big(h,2,8);packet(9,h,4,now);
  const char* m=sim==99?"ACRO":"ACRO*";
  packet(0x21,(const uint8_t*)m,strlen(m)+1,now);
}
bool mockSend(const uint8_t* frame,uint8_t n){
  if(n<8||n>14||frame[1]+2!=n||frame[3]!=0xc8||frame[4]!=0xea||
    (frame[2]!=0x7a&&frame[2]!=0x7c)||frame[n-1]!=test::check(frame+2,n-3))return false;
  if(paused)return true;
  return controller.send(frame+5,n-6,frame[2]==0x7c,replies);
}
}
