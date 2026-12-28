// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <array>
#include <random>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#include "gui/colorlcd/loz/station_tx.h"
#include "gui/colorlcd/loz/loz_link.h"
#include "gui/colorlcd/loz/loz_msp.h"
namespace loz {
StationTx stationTx;
AirInbox airInbox;
Inbox replies;
}
#define PCBTX16SMK3
#define TRACE(...) ((void)0)
#define LUA
#define PPM_CENTER_ADJUSTABLE
using tmr10ms_t=uint32_t;
using swsrc_t=int;
struct ModuleData {struct {int crsfArmingMode,crsfArmingTrigger;} crsf;};
struct {ModuleData moduleData[2];struct {uint8_t modelId[2];} header;} g_model{};
struct {int ppmCenter;} centers[16]{};
static auto limitAddress(int x){return &centers[x];}
static int limit(int a,int v,int b){return std::clamp(v,a,b);}
static tmr10ms_t clk;
static bool swVal,stream=true;
static tmr10ms_t get_tmr10ms(){return clk;}
static bool getSwitch(swsrc_t,int){return swVal;}
static bool TELEMETRY_STREAMING(){return stream;}
static unsigned delivered;
constexpr int UART_SYNC=0xc8,COMMAND_ID=0x32,RECEIVER_ADDRESS=0xec,MODULE_ADDRESS=0xee,RADIO_ADDRESS=0xea,
    SUBCOMMAND_CRSF=0x10, SUBCOMMAND_CRSF_BIND=1, PING_DEVICES_ID=0x28, BROADCAST_ADDRESS=0,
    COMMAND_MODEL_SELECT_ID=5, CHANNELS_ID=0x16, CROSSFIRE_CHANNELS_COUNT=16, NUM_MODULES=2,
    ARMING_MODE_CH5=0, ARMING_MODE_SWITCH=1, SWSRC_NONE=0, CRSF_FRAME_CHANNEL=0, CRSF_FRAME_MODELID=1,
    CRSF_FRAME_MODELID_SENT=2, INTERNAL_MODULE=0,MODULE_MODE_NORMAL=0,MODULE_MODE_BIND=1,TELEMETRY_RX_PACKET_SIZE=128;
struct etx_module_state_t {uint8_t id;};
uint8_t modulePortGetModule(etx_module_state_t* p){return p->id;}
struct {int mode,counter;} moduleState[2]{};
struct {bool queryCompleted;} crossfireModuleStatus[2]{};
struct Output {uint8_t destination=255,size=0,data[64]{};void reset(){destination=255;size=0;}} outputTelemetryBuffer;
uint8_t crc(const uint8_t* data,unsigned len,unsigned poly){
  uint8_t c=0;while(len--){c^=*data++;for(int i=0;i<8;i++)c=(c&0x80)?((c<<1)^poly):(c<<1);}return c;
}
uint8_t crc8(const uint8_t* p,unsigned len){return crc(p,len,0xd5);}
uint8_t crc8_BA(const uint8_t* p,unsigned len){return crc(p,len,0xba);}
namespace stock {
#include "stock.inc"
}
namespace rc {
#include "custom.inc"
}
using Buf=std::array<uint8_t,80>;
static int16_t channels[16];
static unsigned rcEqual,msp,special,armed,requests,airCases;
static uint8_t query[]={0xee,8,0x7a,0xc8,0xea,0x30,0,1,1,0};
static unsigned testFrame(int module=0,int counter=2,int mode=0,bool ping=false,bool lua=false){
  stock::moduleAlive[module]=rc::moduleAlive[module]=true;
  stock::lastAlive[module]=rc::lastAlive[module]=clk;
  auto start=[&]{
    moduleState[module].counter=counter;
    moduleState[module].mode=mode;
    crossfireModuleStatus[module].queryCompleted=!ping;
    outputTelemetryBuffer.reset();
    if(lua){
      outputTelemetryBuffer.destination=module;
      outputTelemetryBuffer.size=8;
      for(int i=0;i<8;i++)outputTelemetryBuffer.data[i]=0x80+i;
    }
  };
  Buf a{},b{};
  uint8_t* p=a.data();
  uint8_t* q=b.data();
  start();stock::setupPulsesCrossfire(module,p,module,channels,16);
  auto state=moduleState[module];
  start();rc::setupPulsesCrossfire(module,q,module,channels,16);
  assert(state.counter==moduleState[module].counter&&state.mode==moduleState[module].mode);
  unsigned n=p-a.data(),m=q-b.data();
  const bool normal=n==27&&a[2]==0x16;
  if(normal) {
    assert(a[26]==crc8(a.data()+2,24));
    // Independently unpack each channel and compare with the input.
    unsigned bits=0,buf=0,pos=3;
    for(int i=0;i<16;i++){
      while(bits<11){buf|=unsigned(a[pos++])<<bits;bits+=8;}
      int v=limit(0,992+((2*centers[i].ppmCenter+1)*4)/5+channels[i]*4/5,1984);
      assert((buf&2047)==unsigned(v));
      buf>>=11;bits-=11;
    }
    assert(bits==0&&pos==25);
  }
  if(m==sizeof(query)&&b[2]==0x7a){
    assert(normal&&module==0&&!mode&&!lua&&stream);
    assert(!memcmp(b.data(),query,sizeof(query)));
    assert(loz::StationTx::frameSafe(a.data(),n,true));
    msp++;
  }else{
    assert(n==m&&a==b);
    if(!normal)special++;
    else {rcEqual++;if(!loz::StationTx::frameSafe(a.data(),n,true))armed++;}
  }
  return m;
}
static void rxTest(){
  etx_module_state_t port{0};
  auto feed=[&](std::initializer_list<uint8_t> pkt,bool good=true){
    uint8_t frame[70]{};
    assert(pkt.size()>=2&&pkt.size()<62);
    frame[0]=0xea;frame[1]=pkt.size()+1;
    memcpy(frame+2,pkt.begin(),pkt.size());
    frame[pkt.size()+2]=crc8(frame+2,pkt.size())^(!good?1:0);
    auto prior=delivered;uint8_t len=uint8_t(pkt.size()+3);
    rc::_processFrames(&port,frame,len);
    assert(!len&&delivered==prior+unsigned(good));airCases++;
  };
  loz::AirStats s;loz::Frame rx;loz::AirPacket a;
  feed({0x14,55,58,98,9,0,2,3,55,99,7},false);
  assert(!loz::airInbox.pop(a));
  port.id=1;
  feed({0x14,55,58,98,9,0,2,3,55,99,7});
  feed({0x7b,0xea,0xc8,0x30,3,1,0,1,49});
  assert(!loz::airInbox.pop(a)&&!loz::replies.pop(rx));
  port.id=0;
  feed({0x14,55,58,98,9,0,2,3,55,99,7});
  feed({0x08,0,242,0,11,0,1,2,73});
  feed({0x21,'A','C','R','O','*',0});
  feed({0x02,0,0,0,1,0,0,0,2,0,25,0,42,3,232,12});
  s.update(loz::airInbox,clk,true);
  assert(s.linked(clk)&&s.lq==98&&s.rssi==-55&&s.snr==9&&s.downlink==99);
  assert(s.volts==242&&s.current==11&&s.mah==258&&s.percent==73&&!strcmp(s.mode,"ACRO*"));
  assert(s.sats==12&&s.course==42&&s.altGps==0&&s.latitude==1&&s.longitude==2);
  feed({0x7b,0xea,0xc8,0x30,3,1,0,1,49},false);
  feed({0x7b,0xec,0xc8,0x30,3,1,0,1,49});
  assert(!loz::replies.pop(rx));
  feed({0x7b,0xea,0xc8,0x30,3,1,0,1,49});
  assert(loz::replies.pop(rx)&&rx.n==6&&rx.bytes[5]==49&&!loz::replies.pop(rx));
  s.update(loz::airInbox,clk+96,true);
  assert(!s.linked(clk+96)&&s.volts<0&&s.sats<0&&s.mode[0]==0);
}
int main(){
  query[9]=crc8(query+2,7);
  std::mt19937 rng(0xe7ced);
  clk=0xffffb000u;
  for(int mode=0;mode<2;mode++){
    auto& c=g_model.moduleData[0].crsf;
    c.crsfArmingMode=mode;c.crsfArmingTrigger=55;
    for(unsigned i=0;i<100000;i++,clk++){
      for(int j=0;j<16;j++){
        channels[j]=(rng()%3073)-1536;
        centers[j].ppmCenter=int(rng()%121)-60;
      }
      swVal=rng()&1;
      assert(testFrame()==27);
    }
    for(int shortTest=0;shortTest<2;shortTest++)for(int hz:{25,50,100,150,250,333,500,1000}){
      unsigned last=0,sent=0,regular=0,id=0;
      uint32_t t0=clk+45;
      for(unsigned i=0;i<4096;i++){
        clk=t0+(100*i)/hz;
        const bool want=shortTest?((i%120)>86):((100*i/hz)%100>=70);
        swVal=want;
        centers[4].ppmCenter=0;channels[4]=want?1024:-1024;
        if(loz::stationTx.state(id)<=0)id=loz::stationTx.offer(query,sizeof(query),clk);
        int n=testFrame();requests++;
        if(want)assert(n==27&&!loz::stationTx.allowed(clk));
        if(n==27)regular++;
        else {assert(n==10&&!want&&regular>=4&&(!sent||clk-last>=6));last=clk;sent++;regular=0;}
      }
      if(shortTest && hz>=500)assert(!sent); // less than 250 ms low per period
      else assert(sent>0);
    }
    swVal=false;channels[4]=-1024;
    for(int i=0;i<40;i++){++clk;testFrame();}
    auto id=loz::stationTx.offer(query,sizeof(query),clk);
    assert(id&&loz::stationTx.state(id)==1);
    assert(testFrame(0,1)==10);
    assert(testFrame(0,2,0,true)==6);
    assert(testFrame(0,2,1)==9);
    assert(testFrame(0,2,0,false,true)==8);
    assert(testFrame(1)==27);
    assert(loz::stationTx.state(id)==1);
    swVal=true;channels[4]=1024;
    assert(testFrame()==27&&loz::stationTx.state(id)<0);
    swVal=false;channels[4]=-1024;
    for(int i=0;i<40;i++){++clk;testFrame();}
    id=loz::stationTx.offer(query,sizeof(query),clk);
    stream=false;assert(testFrame()==27&&loz::stationTx.state(id)<0);
    stream=true;c.crsfArmingTrigger=0;
    if(mode)for(int i=0;i<100;i++){++clk;assert(testFrame()==27&&!loz::stationTx.allowed(clk));}
  }
  rxTest();
  printf("PASS stock 2.12.6 comparison, 200000 randomized RC frames, %u loaded slots, %u identical channel frames, %u protected, %u MSP slots, %u special frames, %u inbound packets\n",requests,rcEqual,armed,msp,special,airCases);
}
