// SPDX-License-Identifier: GPL-2.0-or-later
// Native host regression tests. No hardware, device handles or network I/O.
#include "flight_sim.h"
#include "../mk3src/radio/src/gui/colorlcd/loz/station_tx.h"
#include "../mk3src/radio/src/gui/colorlcd/loz/loz_prefs.h"
#include "../mk3src/radio/src/gui/colorlcd/loz/rates.h"
#include <random>
#include <memory>
using namespace loz;
using test::Data;
static int checks=0;
#define EXPECT(a) do { if(!(a)){std::fprintf(stderr,"FAILED %s at line %d\n",#a,__LINE__);std::abort();} checks++; } while(0)

struct Rig:Port {
  Inbox inbox;
  test::FC fc;
  Reader bf;
  bool linked=true,enabled=true,blocked=false,ground=true;
  bool groundAllowed()const override{return ground;}
  unsigned clock=0;
  bool online()override{return linked;}
  bool canWrite()override{return enabled;}
  bool sendRequest(const uint8_t*p,uint8_t n,bool w)override{return !blocked&&fc.send(p,n,w,inbox);}
  explicit Rig(int api=49):fc(api),bf(*this,inbox){}
  void step(){clock+=3;bf.tick(clock);}
  void run(){
    unsigned steps=0;
    while(bf.busy()&&steps++<2000)step();
    EXPECT(!bf.busy());
  }
  void load(){
    const uint8_t pages[]={4,10,32,34,36,46,48,50,52,84,92,94,105,111,112,125,184,189,238,PortsV2,Craft,Pilot,PidTitle,RateTitle,Band1,Power1};
    EXPECT(bf.query(pages,clock));run();
  }
};
static void protocols(){
  Rig p;
  auto& io=p.bf.io;
  p.fc.silent=true;
  EXPECT(!io.request(70,49,"",0)&&!io.request(71,49,"",0)&&!io.request(72,49,"",0));
  EXPECT(!io.request(79,49,"",0)&&!io.request(80,49,"",0)&&!io.request(81,49,"",0));
  for(int cmd:{35,47,99,202,204,205,206,208,210,214,245,250,254+2,0x3003,0x3012})
    EXPECT(readCode(cmd,49)!=cmd); // some local indices address different, read-only v2 commands
  for(auto bad:{"","set a","a=2",";","r\n","!a","ABC","a.b","a b","a=2\nsave","123456789012345678901234567890123456789012"})
    EXPECT(!io.request(CustomGet,49,bad,0));
  EXPECT(!io.request(CustomGet,48,"p_roll",0));
  int count=0;
  for(int key:{84,int(PortsV2)})for(int chunk:{32,57,58})for(int n:{1,5,27,52,54,55,56,57,58,111,112,254,255,256,511,512,513}){
    EXPECT(io.request(key,49,"",0));
    io.tick(1);
    Data d(n);
    for(int i=0;i<n;i++)d[i]=uint8_t(i+3);
    p.fc.reply(p.inbox,key==84?84:0x1009,d,false,chunk);
    for(int i=0;i<5;i++)io.tick(3+i);
    if(n>512)EXPECT(io.result==Wire::Broken);
    else EXPECT(io.result==Wire::Ready&&io.out.n==n&&!memcmp(io.out.p,d.data(),n));
    count++;
  }
  p.fc.breakSeq=84;
  EXPECT(io.request(84,49,"",0));io.tick(1);
  p.fc.reply(p.inbox,84,Data(188));
  EXPECT(io.tick(2)==Wire::Broken);
  EXPECT(io.request(1,49,"",0));io.tick(1);
  p.fc.reply(p.inbox,2,{0,1,49});EXPECT(io.tick(2)==Wire::Busy);
  EXPECT(io.tick(270)==Wire::Timeout);
  p.fc.silent=false;
  EXPECT(io.request(1,49,"",0xfffffff0));io.tick(0xfffffff2);
  EXPECT(io.tick(4)==Wire::Ready&&io.rtt==20);
  printf("Transport: %d chunk, jumbo and padded boundary cases verified\n",count);
}
static void editTests(){
  int edited=0;
  for(int api=45;api<=49;api++){
    Rig p(api);auto& r=p.bf;p.load();
    EXPECT(r.writable()&&r.known&&r.status.valid&&r.api==api);
    EXPECT(r.b[84].n>140&&r.b[PortsV2].n==46&&r.b[Craft].b(1)==6);
    EXPECT(r.b[Band1].b(0)==1&&r.b[Power1].b(0)==1);
    EXPECT(!r.apply({34,1},2,p.clock));
    EXPECT(!r.apply({112,13},99,p.clock));
    EXPECT(!r.apply({112,0},251,p.clock));
    EXPECT(!r.apply({112,0},45,p.clock));
    EXPECT(!r.apply({36,0,3},0,p.clock));
    EXPECT(!r.applyName(PidTitle,"123456789",p.clock));
    EXPECT(!r.applyName(Craft,"x\ny",p.clock));
    for(auto e:{Param(32,11),Param(34,10),Param(36,0,16),Param(46,4),Param(48,0,3),Param(50,0),Param(52,2),Param(84,10+2*2,1),Param(84,10+2*2,2),Param(84,10+2*1,3),Param(84,statsIndex(r.b[84])+1,6),Param(92,20),Param(94,32),Param(111,0),Param(112,1),Param(125,0),Param(184,4)}){
      int k=e.key;
      auto lim=limits(e,api,r.b[k],r.b);
      int v=paramValue(r.b[k],e,lim.width,api);
      int desired=v==lim.hi?v-1:v+1;
      if(e.key==84&&e.part==1)desired=45;
      if(e.key==92)desired=260;
      EXPECT(lim.ok(v));
      EXPECT(r.apply(e,desired,p.clock));
      EXPECT(!r.apply({112,0},61,p.clock)&&!r.save(p.clock));
      p.run();
      if(r.uncertain||!r.pendingKey(k))printf("API %d field %d/%d/%d failed %s\n",api,k,e.off,e.part,r.message);
      EXPECT(!r.uncertain&&r.pendingKey(k));
      EXPECT(paramValue(r.b[k],e,lim.width,api)==desired);
      if(e.key==84&&e.part==1)EXPECT(osdY(r.b[84].w(e.off))==10);
      if(e.key==48)EXPECT(((r.b[48].d(0)>>(api>=46?22:18))&15)==unsigned(desired));
      if(r.dirty>=7){EXPECT(r.save(p.clock));p.run();EXPECT(!r.dirty&&!r.uncertain);}
      edited++;
    }
    EXPECT(r.applyName(Craft,"DEMO H7",p.clock));p.run();
    EXPECT(r.b[Craft].n==9&&!memcmp(r.b[Craft].p+2,"DEMO H7",7));
    EXPECT(r.save(p.clock));p.run();
    EXPECT(!r.dirty&&!r.uncertain&&p.fc.eeprom==3);
    EXPECT(!r.save(p.clock));
    EXPECT(r.setCli("p_roll"));const uint8_t cli[]={CustomGet};
    EXPECT(r.query(cli,p.clock));p.run();
    EXPECT(api<49?r.b[CustomGet].n==0:r.b[CustomGet].n==11);
    EXPECT(!r.setCli("p_roll=1"));
  }
  printf("MSP 1.45-1.49: %d field transactions, 5 names, 15 explicit saves verified\n",edited);
}
static void safety(){
  for(int scenario=0;scenario<23;scenario++){
    Rig p;auto& r=p.bf;auto& f=p.fc;
    if(scenario==0)f.noUid=true;
    if(scenario==1)f.invalidBoxes=true;
    if(scenario==2)f.shortStatus=true;
    if(scenario==3)f.state[2][2]='X';
    if(scenario==4)f.state[1][2]=50;
    if(scenario==5)f.state[3][0]=25;
    if(scenario==6)f.armed=true;
    if(scenario==7)f.reboot=true;
    if(scenario==8)p.blocked=true;
    p.load();
    if(scenario<=8){
      EXPECT(!r.apply({112,0},48,p.clock));EXPECT(!f.writeCount);continue;
    }
    EXPECT(r.writable());
    if(scenario==9)f.uid++;
    if(scenario==10)f.pid++;
    if(scenario==11)f.rate++;
    if(scenario==12)f.power++;
    if(scenario==13)f.armed=true;
    if(scenario==14)f.state[112][1]++;
    if(scenario==15)f.drop=150;
    if(scenario==16)f.profileChangeAt=f.readCount+6;
    if(scenario==17)f.state[119][0]=1;
    if(scenario==18)f.ignore=true;
    if(scenario==19)f.noAck=true;
    if(scenario==20)f.armedOnApply=true;
    if(scenario==21)f.uidChangeAt=f.readCount+8;
    EXPECT(r.apply({112,0},48,p.clock));
    if(scenario==22){
      while(r.busy()&&!r.sent())p.step();
      p.linked=false;
    }
    p.run();
    EXPECT(!f.eeprom&&!r.dirty);
    if(scenario<=17)EXPECT(f.writeCount==0);
    else EXPECT(r.uncertain&&f.writeCount<=1);
  }
  Rig p;auto& r=p.bf;p.load();
  EXPECT(r.apply({112,0},56,p.clock));p.run();
  p.fc.state[112][0]++;EXPECT(r.save(p.clock));p.run();
  EXPECT(p.fc.eeprom==0&&r.uncertain);r.acknowledge();EXPECT(!r.writable());
  p.load();p.enabled=false;EXPECT(!r.apply({112,1},88,p.clock));
  p.enabled=true;EXPECT(r.apply({112,1},88,p.clock));
  r.stop();EXPECT(!r.busy()&&!r.dirty);
  Rig t;t.load();test::w(t.fc.state[105],6,1520);
  EXPECT(t.bf.apply({112,0},52,t.clock));t.run();EXPECT(!t.fc.writeCount);
  printf("Safety: identity, armed, profile, stale, dropped ACK, changed RAM, stop verified\n");
}
static void discontinuities(){
  for(int fault=0;fault<9;fault++){
    Rig h;auto& r=h.bf;h.load();
    EXPECT(r.apply({112,0},51,h.clock));h.run();
    EXPECT(!r.uncertain&&r.dirty==1&&h.fc.eeprom==0);
    if(fault<7){
      EXPECT(r.save(h.clock));
      if(fault==0)h.fc.drop=150;
      if(fault==1)h.fc.armed=true;
      if(fault==2)h.fc.uid++;
      if(fault==3)h.linked=false;
      if(fault==4)h.fc.state[119][0]=7;
      if(fault==5)h.enabled=false;
      if(fault==6)r.stop();
    }else{
      const uint8_t rc[]={105};
      EXPECT(r.query(rc,h.clock));
      if(fault==7)h.fc.armed=true;
      if(fault==8)h.fc.drop=150;
    }
    h.run();
    EXPECT(!h.fc.eeprom&&r.uncertain&&!r.writable());
    EXPECT(!r.save(h.clock));
    r.acknowledge();
    EXPECT(!r.uncertain&&!r.dirty&&!r.writable()&&!r.usable);
    h.enabled=h.linked=true;h.fc.armed=false;h.fc.drop=0;h.fc.state[119][0]=0;
    h.load();EXPECT(r.writable()&&r.b[112].b(0)==51);
  }
  for(int api=45;api<=49;api++){
    Rig p(api);
    uint8_t seq[21]{};
    for(int i=RxPort;i<=MspSpeedC;i++){
      seq[i-RxPort]=uint8_t(i);
      EXPECT(validKey(settingName(i)));
      EXPECT(readCode(i,api)==(api<49?0:0x3010));
    }
    EXPECT(p.bf.query(seq,p.clock));p.run();
    for(int i=RxPort;i<=MspSpeedC;i++){
      auto& value=p.bf.b[i];
      if(api<49)EXPECT(value.n==0);
      else EXPECT(value.n>strlen(settingName(i))+3);
    }
    EXPECT(!p.fc.eeprom&&!p.fc.writeCount&&p.bf.io.failures==0);
  }
  printf("Recovery: 9 interrupted edit sessions and 21 UART settings on 5 API versions verified\n");
}
static void stress(){
  Rig p;auto& io=p.bf.io;p.fc.silent=true;
  std::mt19937 rng(2134);
  AirInbox in;AirStats air;
  for(int i=0;i<200000;i++){
    uint8_t a[72];
    int len=int(rng()%73);
    for(auto& byte:a)byte=rng();
    if(i%2==0){
      a[1]=uint8_t(len-2);a[2]=0x7b;a[3]=0xea;a[4]=0xc8;
      if(i%4==0){a[5]=0x30;a[7]=84;}
    }else{
      a[1]=uint8_t(len-2);
      const uint8_t ids[]={2,7,8,9,0x14,0x1e,0x21};a[2]=ids[rng()%7];
    }
    p.inbox.accept(a,len);in.accept(a,len,i);air.update(in,i,true);
    if(io.result!=Wire::Busy)io.request(84,49,"",i);
    io.tick(i);
    EXPECT(io.out.n<=512&&air.count<=60);
  }
  uint8_t link[]={234,12,20,67,69,98,6,0,3,4,81,70,2,0};
  uint8_t volts[]={234,10,8,0,241,0,201,0,1,0,88,0};
  air.reset();in.accept(volts,12,20);air.update(in,20,true);EXPECT(air.volts<0);
  in.accept(link,14,21);in.accept(volts,12,21);air.update(in,21,true);
  EXPECT(air.volts==241&&air.mah==256&&air.current==201&&air.lq==98&&air.rssi==-67);
  air.update(in,117,true);EXPECT(air.volts<0&&air.session==1&&!air.linked(117));
  in.accept(link,14,118);air.update(in,118,true);EXPECT(air.linked(118)&&air.volts<0);
  in.accept(link,14,120);in.accept(volts,12,120);air.update(in,119,true);
  EXPECT(air.linked(119)&&air.session==1&&air.volts==241);
  in.accept(link,14,213);air.update(in,215,true);
  EXPECT(air.linked(215)&&air.session==1&&air.volts==241);
  in.accept(link,14,310);air.update(in,310,true);
  EXPECT(air.linked(310)&&air.session==2&&air.volts<0);
  air.reset();in.accept(link,14,UINT32_MAX-20);air.update(in,4,true);
  EXPECT(air.linked(4)&&!air.linked(76));
  air.reset();in.accept(link,14,280);air.update(in,310,true);EXPECT(air.linked(310));
  in.accept(link,14,311);air.update(in,420,true);EXPECT(!air.linked(420));
  printf("Stress: 200,000 random MSP/CRSF inputs, gap handling and expiry verified\n");
}

struct MemoryDisk{
  struct Item{char name[52]{};Saved v{};} slots[12];
  int n=0;
  bool failed=false;
  bool read(const char* path,void* v,unsigned amount){
    for(int i=0;i<n;i++)if(!strcmp(path,slots[i].name)){memcpy(v,&slots[i].v,amount);return true;}
    return false;
  }
  bool write(const char* path,const void* v,unsigned amount){
    int i=0;for(;i<n;i++)if(!strcmp(path,slots[i].name))break;
    EXPECT(i<12);
    if(i==n)n++;
    strcpy(slots[i].name,path);memcpy(&slots[i].v,v,amount);
    if(failed)slots[i].v.check++;
    return true;
  }
};
static void settings(){
  MemoryDisk d;Records<MemoryDisk> pref(d),radio(d);
  pref.load();EXPECT(pref.data.color==0);
  auto val=pref.data;val.color=3;
  EXPECT(pref.save(val));val.color=7;EXPECT(pref.save(val));
  d.failed=true;val.color=5;EXPECT(!pref.save(val));
  pref.load();EXPECT(pref.data.color==7);d.failed=false;
  radio.load("model1.yml");val=Choices();val.cells=6;val.body=2;val.capacity=1400;
  EXPECT(radio.save(val));radio.load("model2.yml");EXPECT(radio.data.body==0&&radio.data.cells==0);
  val.body=3;EXPECT(radio.save(val));radio.load("model1.yml");
  EXPECT(radio.data.cells==6&&radio.data.body==2);
  pref.load();EXPECT(pref.data.color==7);
  val.color=8;EXPECT(!pref.save(val));
  printf("Persistence: dual copies, interrupted write, corruption and per-model selection verified\n");
}
static void curvesAndOutput(){
  for(int api=45;api<=49;api++){
    Rig p(api);
    auto& r=p.bf;p.load();
    OsdInfo h;EXPECT(h.parse(r.b[84])&&h.items>70&&h.timers==2&&h.profiles==3);
    auto z=r.b[84];z.n=17;EXPECT(!h.parse(z));z=r.b[84];z.p[7]=255;EXPECT(!h.parse(z));
    EXPECT(!r.apply({84,98,1},2,p.clock));
    EXPECT(!r.apply({84,statsIndex(r.b[84])+13,6},1,p.clock));
    auto a=r.b[111];
    EXPECT(fabs(rateCurve(a,0,1)-670)<.01);
    EXPECT(fabs(rateCurve(a,0,.5f)-170.9375f)<.1);
    for(int m=0;m<5;m++){
      a.p[22]=m;
      for(int k=0;k<3;k++){
        float prev=-1;
        for(int i=0;i<=1000;i++){
          float value=rateCurve(a,k,i*.001f);
          EXPECT(std::isfinite(value)&&value>=prev&&value<=1998);
          prev=value;
        }
      }
    }
    const uint8_t video[]={88,Band1,Band1+1,Band1+2,Band1+3,Band1+4};
    EXPECT(r.query(video,p.clock));p.run();
    EXPECT(!r.apply({88,3},2,p.clock));
    EXPECT(r.apply({88,2},3,p.clock));p.run();
    EXPECT(r.dirty==1&&r.b[88].w(5)==5732&&p.fc.state[88][2]==3);
    EXPECT(r.apply({88,1},2,p.clock));p.run();
    EXPECT(!r.uncertain&&r.b[88].w(5)==5771&&p.fc.state[88][1]==2);
    EXPECT(r.apply({88,1},1,p.clock));
    p.fc.state[Band1][16]++;p.run();EXPECT(p.fc.writeCount==2);
  }
  printf("Display: explicit API OSD bounds, rate response curves and guarded VTX table verified\n");
}

static void osdControls(){
  for(int api=45;api<=49;api++){
    Rig p(api);p.load();auto& r=p.bf;
    OsdInfo info;EXPECT(info.parse(r.b[84]));
    int t=info.timerAt+1;
    for(int axis=0;axis<3;axis++){
      Param k[]={Param(84,2,8),Param(84,3,8),Param(84,4,8),Param(84,8,8),
                 Param(84,t,9),Param(84,t,10),Param(84,t,11),Param(84,12,7)};
      int value[]={1,35,1420,320,api>=47?4:3,2,6,52+19*64};
      if(axis==0){
        for(int j=0;j<8;j++){
          auto old=p.fc.state[84];auto stop=k[j].off+(j<2?1:2);
          EXPECT(r.apply(k[j],value[j],p.clock));p.run();
          EXPECT(r.dirty==1&&!r.uncertain&&r.b[84].n==old.size());
          for(size_t n=0;n<old.size();n++)if(n<k[j].off||n>=unsigned(stop))EXPECT(old[n]==p.fc.state[84][n]);
        }
        EXPECT(osdX(r.b[84].w(12))==52&&osdY(r.b[84].w(12))==19&&(r.b[84].w(12)&0xf800)==0x800);
        EXPECT(r.b[84].w(t)==(6<<8|2<<4|(api>=47?4:3)));
        EXPECT(!r.apply({84,12,7},53+64,p.clock)&&!r.apply({84,12,7},20*64,p.clock));
        EXPECT(!r.apply({84,3,8},101,p.clock)&&!r.apply({84,1,8},2,p.clock));
        EXPECT(!r.apply({84,t+1,9},2,p.clock)&&!r.apply({84,t,10},3,p.clock));
        EXPECT(!r.apply({84,98,7},3,p.clock)&&!r.apply({84,98,8},3,p.clock));
        EXPECT(r.save(p.clock));p.run();EXPECT(!r.dirty&&!r.uncertain);
      }else if(axis==1){
        p.fc.state[189][0]=30;EXPECT(r.apply({84,12,7},10,p.clock));p.run();
        EXPECT(!r.dirty&&p.fc.writeCount==9);
      }else{
        p.load();EXPECT(!r.apply({84,12,7},10,p.clock));
      }
    }
  }
  printf("OSD: 40 position, timer and display transactions, adjacent bytes and canvas drift verified\n");
}
static void parameters(){
  Rig h;h.load();auto& r=h.bf;
  const uint8_t fields[]={CustomGet,CustomInfo,Info2,Info3,Info4};
  EXPECT(!r.setCli("foo = bar"));
  EXPECT(r.setCli("motor_pwm_protocol"));EXPECT(r.query(fields,h.clock));h.run();
  EXPECT(r.b[CustomInfo].w(0)>90);
  int n=0;
  for(int i=1;i<5;i++){
    auto& v=r.b[fields[i]];if(v.n)n+=int(v.n)-2;
  }
  EXPECT(n==r.b[CustomInfo].w(0));
  EXPECT(r.setCli("p_roll")&&!r.b[Info2].n);
  EXPECT(r.query(fields,h.clock));h.run();
  EXPECT(r.b[CustomInfo].w(0)==r.b[CustomInfo].n-2);
  EXPECT(!r.b[Info2].n&&!r.b[Info3].n&&!r.b[Info4].n);
  EXPECT(!r.io.request(Info2,49,"p_roll",h.clock,2041));
  EXPECT(!r.io.request(CustomInfo,49,"dump;save",h.clock));
  EXPECT(!r.io.request(CustomInfo,48,"p_roll",h.clock));
  EXPECT(!h.fc.writeCount&&!h.fc.eeprom);
  Choices c;for(int i=0;i<4;i++){c.setShortcut(i,i*7+1);EXPECT(c.shortcut(i)==i*7+1);}
  EXPECT(c.valid());c.setShortcut(3,1);EXPECT(!c.valid());
  printf("Parameter metadata: multi-page lookup, range and 4 pinned shortcuts verified\n");
}
static void slots(){
  uint8_t f[14]={0xee,12,0x7a,0xc8,0xea,0x30,0,1,1},out[28]{};
  auto slot=[&](StationTx& g,uint32_t now,unsigned ch=173,uint8_t status=2,bool configured=true){
    memset(out,0,28);
    out[0]=0xee;out[1]=25;out[2]=0x16;out[8]=(ch<<4)&255;out[9]=(ch>>4)&127;out[25]=status;
    auto len=g.selectFrame(out,27,now,configured);
    EXPECT(out[27]==0);
    return len==27?0u:len;
  };
  for(int hz:{25,50,100,150,250,333,500,1000}){
    StationTx gate;uint32_t id=0;unsigned free=0,msp=0,last=0;
    for(unsigned j=32;j>0;j--){
      const auto tm=0xffffffe0u-j;
      EXPECT(slot(gate,tm)==0);
      if(j>7)EXPECT(!gate.offer(f,14,tm));
      ++free;
    }
    for(unsigned i=0;i<10000;i++){
      uint32_t tm=0xffffffe0u+(i*100u)/hz;
      if(!gate.state(id))id=gate.offer(f,14,tm);
      if(gate.state(id)<0){id=gate.offer(f,14,tm);}
      EXPECT(id!=0);
      unsigned n=slot(gate,tm);
      if(n){
        EXPECT(n==14&&!memcmp(f,out,n)&&out[14]==0&&gate.state(id)==0);
        EXPECT(free>=4&&(!msp||tm-last>=6));msp++;last=tm;free=0;
      }else free++;
    }
    EXPECT(msp>0&&msp<=2000);
  }
  StationTx guard;
  EXPECT(!guard.offer(f,14,0));
  for(unsigned i=30;i>0;i--)slot(guard,0u-i);
  EXPECT(!guard.offer(f,13,1));
  uint32_t ticket=guard.offer(f,14,1);EXPECT(ticket&&guard.state(ticket)==1);
  EXPECT(!guard.offer(f,14,2));guard.cancel(ticket);
  EXPECT(!slot(guard,2)&&guard.state(ticket)<0);
  ticket=guard.offer(f,14,4);
  EXPECT(!slot(guard,20)&&guard.state(ticket)<0);
  EXPECT(!slot(guard,23));
  for (int mode : {0,1,2,3,255}){
    for(unsigned ch=0;ch<=2047;ch++){
      StationTx gate;
      for(unsigned t=1;t<30;t++)slot(gate,t);
      auto id=gate.offer(f,14,30);
      EXPECT(id!=0);
      bool ok=mode==0||(mode==2&&ch>0&&ch<800);
      EXPECT(slot(gate,30,ch,mode)==(ok?14:0));
      EXPECT(gate.allowed(30)==ok);
      if(!ok){
        EXPECT(gate.state(id)<0&&!gate.offer(f,14,31));
        for(int i=1;i<=25;i++){slot(gate,30+i);EXPECT(!gate.allowed(30+i));}
        slot(gate,56);EXPECT(gate.allowed(56));
      }
      EXPECT(!gate.allowed(100));
    }
  }
  for(int k=0;k<2;k++){
    StationTx gate;
    for(uint32_t t=0;t<30;t++)slot(gate,t);
    auto id=gate.offer(f,14,30);EXPECT(id!=0);
    EXPECT(!slot(gate,30,173,0,false)&&gate.state(id)<0&&!gate.allowed(31));
    EXPECT(!slot(gate,31,173,0,false));
    for(uint32_t tm=32;tm<=70;tm++)slot(gate,tm);
    id=gate.offer(f,14,71);EXPECT(id);
    EXPECT(!slot(gate,82,173,2,true)&&gate.state(id)<0&&!gate.allowed(82));
    f[2]=0x7c;
  }
  Rig r;
  r.load();
  const uint8_t ks[]={112};
  EXPECT(r.bf.canQuery());
  EXPECT(r.bf.query(ks,r.clock));
  r.step();r.ground=false;r.step();
  EXPECT(!r.bf.busy()&&!r.bf.canQuery()&&!r.bf.writable());
  EXPECT(!r.bf.query(ks,r.clock));
  r.ground=true;
  r.load();
  EXPECT(r.bf.canQuery());
  printf("Scheduling: 80000 slots from 25..1000 Hz, minimum channel quota, wrap, expiry, stop verified\n");
}
static void retriesAndRoutes(){
  {
    Rig p;auto& r=p.bf;
    p.fc.drop=160;const uint8_t keys[]={112,94,111};
    EXPECT(r.query(keys,p.clock));p.run();
    EXPECT(!r.known&&r.usable&&r.b[111].n&&r.retried==1&&r.timeouts==2);
    p.fc.drop=112;EXPECT(r.query(keys,p.clock));p.run();
    EXPECT(r.writable()&&!r.b[112].n&&r.b[94].n&&r.b[111].n&&r.retried==2);
    p.fc.drop=0;p.fc.breakSeq=94;
    EXPECT(r.query(keys,p.clock));while(!r.broken&&r.busy())p.step();
    p.fc.breakSeq=0;p.run();
    EXPECT(r.broken==1&&r.retried==3&&r.b[94].n==61&&r.b[112].n==15);
    EXPECT(!p.fc.writeCount);
  }
  for(int api=45;api<=49;api++){
    Rig p(api);p.load();auto& r=p.bf;
    ModeRoute m;
    EXPECT(!m.load(r.b,0)&&!m.load(r.b,60));
    EXPECT(m.load(r.b,1));m.aux=5;m.low=16;m.high=32;m.logic=1;
    EXPECT(r.applyMode(m,p.clock));p.run();
    EXPECT(!r.uncertain&&r.dirty==1&&r.b[34].b(5)==5&&r.b[238].b(5)==1&&r.b[34].b(7)==32);
    int slot=ModeRoute::freeSlot(r.b);EXPECT(slot==5);
    EXPECT(m.load(r.b,slot,2));m.aux=3;
    EXPECT(r.applyMode(m,p.clock));p.run();
    EXPECT(!r.uncertain&&r.b[34].b(20)==2&&r.b[238].b(16)==2&&r.dirty==1);
    m.remove=true;
    EXPECT(r.applyMode(m,p.clock));p.run();EXPECT(ModeRoute::empty(r.b,slot));
    EXPECT(!r.applyMode(m,p.clock));
    EXPECT(m.load(r.b,1));
    m.low=32;EXPECT(!r.applyMode(m,p.clock));m.low=16;
    m.aux=0;EXPECT(!r.applyMode(m,p.clock));m.aux=12;EXPECT(!r.applyMode(m,p.clock));
    m.aux=4;
    for(int id:{0,26,27,29,31,36,45,46,50,59,255}){m.id=id;EXPECT(!r.applyMode(m,p.clock));}
    EXPECT(r.save(p.clock));p.run();EXPECT(!r.dirty&&!r.uncertain&&p.fc.eeprom==1);
    PortRoute port;const auto& a=r.b[PortsV2];
    EXPECT(!port.load(api,a,0)&&!port.load(api,a,2));
    if(api==49){EXPECT(!port.load(api,a,1));continue;}
    EXPECT(port.load(api,a,1));
    int move=70;
    port.choice=3;port.speed[1]=4;
    EXPECT(!port.check(api,a,move)&&move==3);
    auto old=p.fc.state[PortsV2];EXPECT(r.applyPort(port,p.clock));p.run();
    EXPECT(!r.uncertain&&r.dirty==1&&a.d(11)==2&&a.b(16)==4&&a.d(29)==0);
    for(int i=0;i<a.n;i++)if(i!=11&&i!=16&&i!=29)EXPECT(a.b(i)==old[i]);
    EXPECT(port.load(api,a,3));port.choice=2;
    EXPECT(!r.applyPort(port,p.clock)); // another UART already hosts SmartAudio
    EXPECT(port.load(api,a,4));port.choice=2;
    EXPECT(r.applyPort(port,p.clock));p.run();EXPECT(a.d(38)==131073u);
    EXPECT(r.save(p.clock));p.run();EXPECT(!r.dirty&&!r.uncertain&&p.fc.eeprom==2);
    EXPECT(port.load(api,a,4));port.choice=1;
    p.fc.state[PortsV2][16]++;
    int writes=p.fc.writeCount;EXPECT(r.applyPort(port,p.clock));p.run();
    EXPECT(!r.uncertain&&!r.dirty&&writes==p.fc.writeCount);
  }
  for(int fault=0;fault<6;fault++){
    Rig p(46);p.load();auto& r=p.bf;ModeRoute m;
    EXPECT(m.load(r.b,1));m.aux=4;
    if(fault==0)p.fc.state[238][5]=1;
    if(fault==1)p.fc.state[119].pop_back();
    if(fault==2)p.fc.noAck=true;
    if(fault==3)p.fc.state[105].resize(10);
    EXPECT(r.applyMode(m,p.clock));p.run();
    if(fault<4){EXPECT(!r.dirty&&p.fc.writeCount==(fault==2?1:0));continue;}
    EXPECT(r.dirty==1&&!r.uncertain);
    if(fault==4)p.fc.state[238][5]=1;
    else p.fc.state[34][5]++;
    EXPECT(r.save(p.clock));p.run();EXPECT(!p.fc.eeprom&&r.uncertain);
  }
  printf("Routes: 5 mode schemas, 4 UART schemas, dual table drift, no write retry, read recovery verified\n");
}
static void readNamed(Rig& p,const char* name){
  auto& r=p.bf;EXPECT(r.setCli(name));
  uint8_t keys[40]={CustomGet,CustomInfo,Info2,Info3,Info4};int n=5;
  if(settingSlot(name)){
    keys[n++]=PortsV2;
    for(auto k:uartBindings)keys[n++]=k;
  }
  EXPECT(r.query(keys,n,p.clock));p.run();
}
static void namedTests(){
  int num=0;
  for(int i=0;i<settingGroupCount;i++){
    const auto& g=settingGroups[i];
    EXPECT(g.first==num&&g.count>0&&g.count<=120);num+=g.count;
  }
  EXPECT(num==settingCount);
  for(int i=0;i<num;i++){
    const char* k=settingCatalog[i];EXPECT(allowedName(k));
    for(int j=0;j<i;j++)EXPECT(strcmp(k,settingCatalog[j]));
  }
  for(int api=45;api<=49;api++){
    Rig h(api);h.load();auto& r=h.bf;auto& fc=h.fc;
    readNamed(h,"p_roll");
    if(api<49){EXPECT(!r.applySetting(61,h.clock)&&!fc.writeCount);continue;}
    EXPECT(!r.applySetting(-1,h.clock)&&!r.applySetting(251,h.clock)&&!r.applySetting(45,h.clock));
    EXPECT(r.applySetting(61,h.clock));h.run();
    EXPECT(r.dirty==1&&fc.state[112][0]==61&&!r.uncertain);
    readNamed(h,"gyro_lpf1_type");EXPECT(r.applySetting(2,h.clock));h.run();
    EXPECT(r.dirty==2&&!strcmp(r.pendingName(1),"gyro_lpf1_type")&&fc.settings["gyro_lpf1_type"]=="PT2");
    readNamed(h,"rssi_offset");EXPECT(r.applySetting(-10,h.clock));h.run();
    EXPECT(r.dirty==3&&fc.settings["rssi_offset"]=="-10");
    readNamed(h,"telemetry_disabled_voltage");EXPECT(r.applySetting(1,h.clock));h.run();
    EXPECT(r.dirty==4&&fc.settings["telemetry_disabled_voltage"]=="ON");
    readNamed(h,"p_roll");EXPECT(r.applySetting(59,h.clock));h.run();
    EXPECT(r.dirty==4&&fc.state[112][0]==59&&!r.uncertain);
    readNamed(h,"motor_pwm_protocol");EXPECT(!r.applySetting(0,h.clock));
    EXPECT(r.save(h.clock));h.run();EXPECT(!r.uncertain&&!r.dirty&&fc.eeprom==1);
    readNamed(h,"gps_uart");
    for(int v:{1,2,3,4,5,6,7})EXPECT(!r.applySetting(v,h.clock));
    EXPECT(r.applySetting(0,h.clock));h.run();EXPECT(fc.settings["gps_uart"]=="NONE"&&r.dirty==1);
    readNamed(h,"esc_sensor_uart");EXPECT(r.applySetting(4,h.clock));h.run();
    EXPECT(fc.settings["esc_sensor_uart"]=="UART3"&&r.dirty==2);
    readNamed(h,"msp_1_uart");EXPECT(!r.applySetting(4,h.clock)&&!r.applySetting(0,h.clock));
    readNamed(h,"rx_uart");EXPECT(!r.applySetting(2,h.clock));
    readNamed(h,"msp_1_baud");EXPECT(!r.applySetting(3,h.clock));
    readNamed(h,"gps_baud");EXPECT(r.applySetting(4,h.clock));h.run();
    EXPECT(r.dirty==3&&fc.settings["gps_baud"]=="57600");
    fc.settings["esc_sensor_uart"]="NONE";EXPECT(r.save(h.clock));h.run();EXPECT(r.uncertain&&fc.eeprom==1);
  }
  for(auto text:{"pgn=1\ntype=lookup\nvalues=45,45\ndefault=45","pgn=5\ntype=uint8\nmin=0\nmax=256\ndefault=45",
        "pgn=1\ntype=int8\nmin=0\nmin=0\nmax=100\ndefault=45","pgn=1\ntype=lookup\nvalues=45,A;SAVE\ndefault=45",
        "pgn=1\ntype=lookup\nvalues=45,A=2\ndefault=45","pgn=1\ntype=uint8\nmin=0\nmax=90",
        "pgn=1\ntype=int32\nmin=0\nmax=4294967296\ndefault=45"}){
    Rig p;p.fc.descriptions["p_roll"]=text;readNamed(p,"p_roll");
    EXPECT(p.bf.spec.parse(p.bf.b,"p_roll")!=nullptr);
    EXPECT(!p.bf.applySetting(1,p.clock)&&!p.fc.writeCount);
  }
  for(int fault=0;fault<6;fault++){
    Rig p;auto& r=p.bf;readNamed(p,fault==5?"gps_uart":"p_roll");
    if(fault==0)p.fc.descriptions["p_roll"]="pgn=7\ntype=uint8\nmin=0\nmax=250\ndefault=45";
    if(fault==1)p.fc.badEcho=true;
    if(fault==2)p.fc.noAck=true;
    if(fault==3)p.fc.ignore=true;
    if(fault==4)p.fc.state[112][0]=44;
    if(fault==5)p.fc.settings["rx_uart"]="UART3";
    EXPECT(r.applySetting(fault==5?0:57,p.clock));p.run();
    EXPECT(!r.dirty&&p.fc.eeprom==0);
    EXPECT((fault>=1&&fault<=3)?(p.fc.writeCount==1&&r.uncertain):p.fc.writeCount==0);
  }
  printf("Setting index: %d names, %d groups. Exact multi-name saves, bounds, signed, enum, bitset, UART, stale metadata and invalid echo verified\n",num,settingGroupCount);
}
static void extraFields(){
  int edits=0;
  for(int api=45;api<=49;api++){
    Rig p(api);auto& r=p.bf;auto& f=p.fc;
    const uint8_t all[]={32,36,40,44,56,84,94,105,111,112,120,125,127,131,132,133,184,240,LedOptions,PowerProfile,PowerTitle,Msg0,Msg1,Msg2,Msg3};
    EXPECT(r.query(all,p.clock));p.run();
    auto test=[&](Param e,int val){
      const int k=e.key;auto& b=r.b[k];
      auto l=limits(e,api,b,r.b);
      if(!l.ok(val))printf("Bad limit 1.%d %u/%u/%u => %d\n",api,e.key,e.off,e.part,val);
      EXPECT(l.ok(val));
      auto before=f.state[k];
      if(!r.apply(e,val,p.clock)){printf("Refused 1.%d %u/%u/%u => %d, dirty %d\n",api,e.key,e.off,e.part,val,r.dirty);EXPECT(false);}
      p.run();if(!r.pendingKey(k)||r.uncertain)printf("Readback 1.%d %u/%u/%u => %d, %s\n",api,e.key,e.off,e.part,val,r.message);
      EXPECT(!r.uncertain&&r.pendingKey(k));
      EXPECT(paramValue(b,e,l.width,api)==val&&before.size()==b.n);
      EXPECT(!memcmp(b.p,f.state[k].data(),b.n));
      for(int i=0;i<b.n;i++){
        if(i>=e.off&&i<e.off+l.width)continue;
        if(k==84&&e.part>=32&&i>=e.off-3&&i<e.off-1)continue;
        EXPECT(b.b(i)==before[i]);
      }
      if(r.dirty>=8){EXPECT(r.save(p.clock));p.run();EXPECT(!r.dirty);}
      edits++;
    };
    test({112,9},55);test({112,10},76);test({112,11},80);test({112,12},42);
    test({111,22},4);
    test({40,4},399);test({40,6},-87);
    EXPECT(!r.apply({40,4},0,p.clock));
    test({56,4},111);test({56,5},11);test({56,6},2);
    EXPECT(!r.apply({56,5},0,p.clock));
    int ota=f.state[44][32];
    EXPECT(!r.apply({44,32},0,p.clock)&&!r.apply({44,38},0,p.clock));
    test({44,22},32);
    EXPECT(!f.reboot&&f.state[44][32]==ota);
    test({120,0},1100);test({120,2},1830);test({120,4},1460);test({120,6},-55);
    EXPECT(!r.apply({120,2},1200,p.clock));
    test({125,1},62);if(api>=47)test({125,2},12);
    test({127,11},5);test({131,7},12);
    if(api==49)test({131,10},2010);
    for(int i=0;i<6;i++)test({132,i},i==1?4:!r.b[132].b(i));
    if(api>=46)test({133,0},api>=47?-12:12);
    test({240,0},-44);test({240,2},15);
    test({184,5,9},1);test({184,0,8},1);test({36,0,27},1);
    if(api>=46){test({LedOptions,0},55);test({LedOptions,1},48);test({LedOptions,3},450);}
    OsdInfo os;EXPECT(os.parse(r.b[84]));
    test({84,os.tail+1,12},2);test({84,os.tail+2,12},3);
    test({84,os.tail+3,12},18);test({84,os.tail+4,12},12);
    EXPECT(!r.apply({84,os.alerts+3,32+2},0,p.clock));
    test({84,os.alerts+3,32+4},0);
    if(api>=46)test({84,os.tail+5,12},42);
    if(api>=47)test({84,os.tail+7,12},-98);
    if(api>=48){
      test({PowerProfile,1},325);test({PowerProfile,3},435);test({PowerProfile,5},355);
      test({PowerProfile,7},415);test({PowerProfile,9},1800);test({PowerProfile,12},22);
      EXPECT(!r.apply({PowerProfile,7},299,p.clock));
      EXPECT(r.applyName(PowerTitle,"FIVE",p.clock));p.run();EXPECT(r.pendingKey(PowerTitle));
    }
    if(api>=47){EXPECT(r.applyName(Msg0,"RACE ONE",p.clock));p.run();EXPECT(r.b[Msg0].b(1)==8);}
    else EXPECT(!r.applyName(Msg0,"RACE",p.clock));
    if(r.dirty){EXPECT(r.save(p.clock));p.run();EXPECT(!r.uncertain&&!r.dirty);}
    for(int off:{25,26,27,30,31}){
      Rig t(api);auto& u=t.bf;uint8_t fields[]={44,112};
      EXPECT(u.query(fields,t.clock));t.run();
      if(api<47&&off==27){EXPECT(!u.apply({44,off},25,t.clock));continue;}
      EXPECT(u.apply({44,off},off==31?0:47,t.clock));t.run();
      EXPECT(u.pendingKey(44)&&!u.uncertain&&u.canSave()&&!u.writable()&&u.status.reboot);
      EXPECT(!u.apply({112,0},54,t.clock));EXPECT(u.save(t.clock));t.run();
      EXPECT(!u.dirty&&!u.uncertain&&!u.writable()&&t.fc.eeprom==1&&t.fc.state[44][32]==ota);
      edits++;
    }
    Rig changed(api);auto& b=changed.bf;uint8_t req[]={44};
    EXPECT(b.query(req,changed.clock));changed.run();changed.fc.state[44][32]^=1;
    EXPECT(b.apply({44,22},27,changed.clock));changed.run();EXPECT(!changed.fc.writeCount);
  }
  printf("Versioned fields: %d additional writes incl. calibration, OSD, GPS, LED, battery, servos, RC smoothing and verified save after reboot flag\n",edits);
}
static void auxiliaryTests(){
  EXPECT(!strcmp(adjustmentName(25,46),"ROLL RC RATE")&&!strcmp(adjustmentName(25,48),"PID AUDIO"));
  for(int api=45;api<=49;api++){
    Rig p(api);p.load();auto& r=p.bf;
    const int step=numAdjustmentBytes(api);
    EXPECT(AdjRoute::freeSlot(r.b[52],api)==1);
    AdjRoute a;EXPECT(a.load(r.b,api,1));a.type=13;a.control=5;a.source=4;
    EXPECT(r.applyAdjustment(a,p.clock));p.run();
    EXPECT(!r.uncertain&&r.dirty==1&&r.b[52].b(step+4)==13);
    EXPECT(a.load(r.b,api,1)&&!a.fresh);
    a.control=0;EXPECT(!r.applyAdjustment(a,p.clock));
    a.control=5;a.source=5;EXPECT(!r.applyAdjustment(a,p.clock));
    a.source=4;a.type=lastAdjustment(api)+1;EXPECT(!r.applyAdjustment(a,p.clock));
    a.type=2;a.remove=true;EXPECT(r.applyAdjustment(a,p.clock));p.run();
    EXPECT(AdjRoute::blank(r.b[52],step,step));EXPECT(r.save(p.clock));p.run();
    EXPECT(a.load(r.b,api,1));a.type=23;a.control=1;a.source=5;
    int writes=p.fc.writeCount;
    EXPECT(r.applyAdjustment(a,p.clock));p.run(); // active switch must abort
    EXPECT(writes==p.fc.writeCount&&!r.dirty);
    p.load();
    const uint8_t keys[]={88,Band1+4,Power1,Power1+1,Power1+2};
    EXPECT(r.query(keys,p.clock));p.run();
    EXPECT(r.apply({88,3},2,p.clock));p.run();
    EXPECT(!r.uncertain&&r.pendingKey(88)&&p.fc.state[88][3]==2&&r.b[88].w(5)==5658);
    EXPECT(r.apply({88,8},2,p.clock));p.run();
    EXPECT(r.b[88].b(8)==2&&r.b[88].b(3)==2&&r.b[88].b(4)==0);
    EXPECT(!r.apply({88,3},4,p.clock)&&!r.apply({88,4},1,p.clock));
    EXPECT(r.save(p.clock));p.run();writes=p.fc.writeCount;
    EXPECT(r.apply({88,3},3,p.clock));p.fc.state[Power1+2].back()++;p.run();
    EXPECT(writes==p.fc.writeCount);
    p.fc.state[88][4]=1;EXPECT(r.query(keys,p.clock));p.run();
    EXPECT(!r.apply({88,3},1,p.clock));
  }
  printf("Adjustments + VTX: versioned actions, add/remove, protected/active AUX, power table drift and Pit gate verified\n");
}
static void structuredTests(){
  int total=0;
  const int counts[]={115,118,120,122};
  for(int api=45;api<=49;api++){
    Rig p(api);auto& r=p.bf;
    const uint8_t keys[]={32,40,44,50,56,84,92,94,111,112,125,131,132,184,LedOptions};
    EXPECT(r.query(keys,p.clock));p.run();
    for(auto &m:legacyNames)if(m.available(api)){
      EXPECT(legacyFind(m.name,api)==&m&&m.group<legacyGroupCount);
      auto& block=r.b[m.key];
      int offset=m.offset(block);EXPECT(block.has(offset,m.width));
      const Param f(m.key,offset,m.part);auto val=paramValue(block,f,m.width,api);
      if(m.key==92&&FilterPair::find(offset)>=0){
        FilterPair pair;EXPECT(pair.load(api,block,offset));continue;
      }
      if(api<47&&m.key==94&&offset==41){
        EXPECT(!limits(f,api,block,r.b).width);
        // Old D_min yaw can only become positive after D_yaw is positive.
        r.b[112].p[8]=5;
      }
      auto bound=limits(f,api,block,r.b);
      if(!bound.ok(val)||bound.width!=m.width)printf("index unavailable %d %s %d/%d -> %d [%d,%d]\n",api,m.name,m.key,offset,val,bound.lo,bound.hi);
      EXPECT(bound.ok(val)&&bound.width==m.width);
      Change edit;
      bool works=false;
      for(int sign:{1,-1,2,-2}){
        int v=val+sign;
        if(!bound.ok(v)||!edit.make(f,v,api,r.b))continue;
        EXPECT(edit.len>0&&edit.len<=sizeof(edit.data)&&edit.code!=0x3010);
        EXPECT(paramValue(edit.desired,f,m.width,api)==v&&edit.original.same(block));
        works=true;break;
      }
      if(!works)printf("index locked %d %s\n",api,m.name);
      EXPECT(works);
      if(api<47&&m.key==94&&offset==41)r.b[112].p[8]=0;
    }
    if(api<49){
      EXPECT(legacyCount(-1,api)==counts[api-45]);
      for(auto name:legacyCommon)EXPECT(legacyFind(name,api));
      total+=legacyCount(-1,api);
      for(int i=0;i<legacyGroupCount;++i)EXPECT(legacyCount(i,api)>0&&legacyCount(i,api)<=120);
    }
    EXPECT(!legacyFind("p_roll=50",api)&&!legacyFind("serialrx_provider",api));
    auto& a=r.b[92];auto& b=r.b[94];
    EXPECT(!limits({92,3},api,a,r.b).ok(501)&&limits({92,3},api,a,r.b).ok(500));
    EXPECT(limits({94,53},api,b,r.b).hi==(api==45?150:200));
    EXPECT(limits({94,49},api,b,r.b).ok(200));
    EXPECT(limits({94,17},api,b,r.b).hi==(api==45?90:api==46?85:80));
    EXPECT(limits({112,11},api,r.b[112],r.b).ok(0)==(api==45));
    EXPECT(limits({32,3},api,r.b[32],r.b).hi==20000);
    FilterPair z;
    EXPECT(!z.load(api,a,3)&&!z.load(api,a,6)&&!z.load(api,a,55));
    for(int start:{5,9,13,29,33}){
      EXPECT(z.load(api,a,start+2)&&z.index==start);
      auto keep=p.fc.state[92];int tx=p.fc.writeCount;
      z.hz[0]=z.hz[1]=200;EXPECT(!r.applyPair(z,p.clock));
      z.hz[0]=0;EXPECT(!r.applyPair(z,p.clock));
      z.hz[0]=1001;EXPECT(!r.applyPair(z,p.clock));
      z.hz[0]=z.dynamic()?100:300;
      EXPECT(r.applyPair(z,p.clock));p.run();
      EXPECT(a.w(start)==z.hz[0]&&a.w(start+2)==200&&!r.uncertain&&p.fc.writeCount==tx+1);
      for(int i=0;i<a.n;i++)if(i<start||i>=start+4)EXPECT(keep[i]==a.p[i]);
      EXPECT(!r.applyPair(z,p.clock));
      z.hz[0]=z.hz[1]=0;EXPECT(r.applyPair(z,p.clock));p.run();
      EXPECT(!r.uncertain&&a.d(start)==0);
    }
    EXPECT(r.save(p.clock));p.run();EXPECT(!r.dirty&&!r.uncertain&&p.fc.eeprom==1);
    EXPECT(z.load(api,a,5));z.hz[0]=300;z.hz[1]=180;
    p.fc.state[92][1]++;int writes=p.fc.writeCount;
    EXPECT(r.applyPair(z,p.clock));p.run();EXPECT(!r.dirty&&p.fc.writeCount==writes);
  }
  printf("Index: %d name/version bindings, sorted pairs and 50 joint filter writes verified\n",total);
}
static void switchingTests(){
  int transitions=0;
  for(int api=45;api<=49;api++){
    Rig p(api);auto& r=p.bf;auto& fc=p.fc;
    if(api==47)fc.rateCount=6;
    if(api==49)fc.pidCount=3;
    p.load();
    EXPECT(r.status.rateCount==(api==47?6:4));
    EXPECT(!r.switchProfile(-1,0,p.clock)&&!r.switchProfile(3,1,p.clock));
    EXPECT(!r.switchProfile(2,4,p.clock));
    if(api<48)EXPECT(!r.switchProfile(2,1,p.clock));
    for(int kind=0;kind<(api<48?2:3);kind++){
      Status before=r.status;int count=before.groups(kind);int old=before.selected(kind);
      EXPECT(!r.switchProfile(kind,-1,p.clock)&&!r.switchProfile(kind,old,p.clock));
      EXPECT(!r.switchProfile(kind,count,p.clock));
      int dest=count-1;
      EXPECT(r.switchProfile(kind,dest,p.clock));p.run();
      EXPECT(r.dirty==1&&r.pendingKey(150)&&!r.uncertain);
      EXPECT(before.select(kind,dest)&&before.sameProfiles(r.status));
      EXPECT(!r.b[92].n&&!r.b[94].n&&!r.b[112].n&&!r.b[111].n&&!r.b[PidTitle].n&&!r.b[CustomGet].n);
      EXPECT(!r.switchProfile(kind,old,p.clock));
      p.load();
      if(!kind){
        EXPECT(r.b[112].b(0)==45+dest);
        EXPECT(r.apply({112,0},65,p.clock));p.run();
        EXPECT(r.dirty==2&&!r.uncertain);
      }
      int saves=fc.eeprom;
      EXPECT(r.save(p.clock));p.run();
      EXPECT(!r.dirty&&!r.uncertain&&fc.eeprom==saves+1);
      EXPECT(r.switchProfile(kind,old,p.clock));p.run();
      EXPECT(r.status.selected(kind)==old&&r.dirty&&!r.uncertain);
      EXPECT(r.save(p.clock));p.run();p.load();
      EXPECT(!r.uncertain&&!r.dirty&&r.b[112].b(0)==45);
      transitions+=2;
    }
    EXPECT(r.apply({112,0},43,p.clock));p.run();
    EXPECT(!r.switchProfile(0,1,p.clock));
  }
  for(int i=0;i<8;i++){
    Rig p;auto& r=p.bf;auto& f=p.fc;p.load();
    EXPECT(r.switchProfile(0,1,p.clock));
    if(!i)f.ignore=true;
    if(i==1)f.noAck=true;
    if(i==2)f.pidCount=3;
    if(i==3)f.armed=true;
    if(i==4)f.uid++;
    if(i==5)f.rate=2;
    if(i==6)test::w(f.state[105],6,1111);
    if(i==7)f.profileChangeAt=f.readCount+7;
    p.run();
    bool emitted=i<2||i==7;
    EXPECT(!r.dirty&&!r.canSave()&&!f.eeprom&&f.writeCount==int(emitted));
    EXPECT(r.uncertain==emitted);
  }
  printf("Profiles: %d verified profile switches and 8 fault paths, independent banks and guarded save\n",transitions);
}
int main(){
  setbuf(stdout,nullptr);
  switchingTests();structuredTests();auxiliaryTests();extraFields();namedTests();retriesAndRoutes();parameters();slots();protocols();editTests();safety();discontinuities();stress();osdControls();settings();curvesAndOutput();
  printf("PASS  %d assertions; Reader %zu bytes, air queue %zu bytes\n",checks,sizeof(Reader),sizeof(AirInbox));
}
