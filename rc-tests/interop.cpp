// SPDX-License-Identifier: GPL-3.0-or-later
// The BF version under test owns reassembly, segmentation, sequence numbers,
// jumbo lengths and the error flag. The aircraft state and UART are simulated.
#include "flight_sim.h"
#include <cstdio>
#include <cassert>
extern "C" {
void initSharedMsp(void);
bool handleMspFrame(uint8_t*,uint8_t,uint8_t*);
bool sendMspReply(uint8_t,void(*)(uint8_t*,uint8_t));
}
using namespace loz;
using test::Data;
struct Harness;
static Harness* rig;
static void receive(uint8_t*,uint8_t);
struct Harness:Port {
  Inbox inbox;
  Reader reader;
  test::FC fc;
  bool setter=false;
  int expectedSize=-1;
  int packets=0,commands=0;
  uint32_t now=0;
  int mtu=58;
  Harness(int api):reader(*this,inbox),fc(api){rig=this;initSharedMsp();}
  bool online()override{return true;}
  bool canWrite()override{return true;}
  bool sendRequest(const uint8_t* p,uint8_t n,bool set)override{
    assert(n<=8&&n>0);
    uint8_t scratch[8]={},skip=0;
    memcpy(scratch,p,n);
    setter=set;
    if(handleMspFrame(scratch,n,&skip)){
      // EEPROM skip is a physical scheduler concern; record it, drain the
      // one complete reply. Do not implement any BF MSP framing in this shim.
      unsigned guard=0;
      while(sendMspReply(mtu,receive)){assert(++guard<30);}
    }
    return true;
  }
  void settle(){
    for(int i=0;i<2000&&reader.busy();i++){now+=3;reader.tick(now);}
    assert(!reader.busy());
    if(reader.uncertain||reader.io.failures)fprintf(stderr,"Failure: %s\n",reader.message);
    assert(!reader.uncertain&&reader.io.failures==0);
  }
  void test(int api){
    const uint8_t keys[]={112,94,92,84,189,111,125,PortsV2,Craft,Pilot,46,48,238,34,32,36,105};
    auto& b=reader;
    assert(b.query(keys,now));settle();
    assert(b.known&&b.writable()&&b.api==api);
    for(int k:keys)assert(b.b[k].n==fc.state[k].size());
    assert(b.apply({112,0},46,now));settle();
    assert(b.b[112].b(0)==46);
    assert(b.apply({84,12,7},52+19*64,now));settle();
    assert(osdX(b.b[84].w(12))==52);
    assert(b.apply({84,3,8},29,now));settle();
    assert(b.b[84].b(3)==29);
    assert(b.applyName(Craft,"LOZ5I3I4 TEST",now));settle();
    assert(b.b[Craft].n==15&&b.dirty==3);
    assert(b.apply({94,8},42,now));settle();
    assert(b.b[94].b(8)==42);
    ModeRoute route;
    assert(route.load(b.b,5,1));route.aux=5;route.logic=1;
    assert(b.applyMode(route,now));settle();
    assert(b.b[34].b(21)==5&&b.b[238].b(17)==1);
    if(api<49){
      PortRoute port;assert(port.load(api,b.b[PortsV2],1));port.choice=3;
      assert(b.applyPort(port,now));settle();
      assert(b.b[PortsV2].d(11)==2&&b.b[PortsV2].d(29)==0);
    }
    assert(b.save(now));settle();assert(!b.dirty&&fc.eeprom==1);
    if(api==49){
      const uint8_t p[]={RxPort,ProtoA,Cli1,CustomGet,CustomInfo,Info2,Info3,Info4};
      assert(b.setCli("p_roll"));assert(b.query(p,now));settle();
      assert(b.b[RxPort].n&&b.b[ProtoA].n&&b.b[CustomGet].n&&b.b[CustomInfo].n);
      assert(b.applySetting(47,now));settle();
      assert(fc.state[112][0]==47);
      assert(b.setCli("gyro_lpf1_type"));assert(b.query(p,now));settle();
      assert(b.applySetting(2,now));settle();
      assert(b.dirty==2&&fc.settings.at("gyro_lpf1_type")=="PT2");
      assert(b.save(now));settle();assert(!b.dirty&&fc.eeprom==2);
    }
    auto& io=b.io;
    for(int maxLen:{58,57,32}){
      mtu=maxLen;
      for(int n:{1,2,27,28,29,30,31,32,33,52,53,54,55,56,57,58,59,111,112,115,129,200,254,255,256,270,295,310,320,321,383,432,511,512}){
        if(n>INTEROP_OUT)continue;
        for(int key:{84,int(PortsV2)}){
          expectedSize=n;
          assert(io.request(key,api,"",now));
          for(int i=0;i<25&&io.result==Wire::Busy;i++)io.tick(++now);
          assert(io.result==Wire::Ready&&io.out.n==n);
          for(int j=0;j<n;j++)assert(io.out.b(j)==((j+77)&255));
        }
      }
    }
    expectedSize=-2;
    assert(io.request(84,api,"",now));io.tick(++now);
    assert(io.tick(++now)==Wire::Refused);
    printf("PASS 1.%d / %d transactions / %d reply fragments / input %d / output %d\n",
           api,commands,packets,INTEROP_IN,INTEROP_OUT);
  }
};
static void receive(uint8_t* p,uint8_t n){
  assert(n&&n<=58);
  uint8_t frame[64]={0xea,uint8_t(n+4),0x7b,0xea,0xc8};
  memcpy(frame+5,p,n);frame[5+n]=test::check(frame+2,n+3);
  rig->inbox.accept(frame,6+n);rig->packets++;
}
extern "C" int controllerAnswer(int cmd,const uint8_t* bytes,int n,uint8_t* out,int limit){
  ++rig->commands;
  if(rig->expectedSize==-2)return -1;
  if(rig->expectedSize>=0){
    assert(rig->expectedSize<=limit);
    for(int i=0;i<rig->expectedSize;i++)out[i]=uint8_t(i+77);
    return rig->expectedSize;
  }
  auto& fc=rig->fc;
  Data arg(bytes,bytes+n);
  if(rig->setter){
    if(!fc.apply(cmd,arg))return -1;
    if(cmd!=0x3010)return 0;
    assert(n<=limit);memcpy(out,bytes,n);return n;
  }
  Data reply=fc.read(cmd,arg);
  if(reply.empty()||int(reply.size())>limit)return -1;
  memcpy(out,reply.data(),reply.size());return int(reply.size());
}
int main(int argc,char** argv){
  assert(argc==2);
  int api=atoi(argv[1]);Harness h(api);h.test(api);
}
