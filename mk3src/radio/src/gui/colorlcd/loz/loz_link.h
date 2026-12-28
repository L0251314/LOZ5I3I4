// SPDX-License-Identifier: GPL-2.0-or-later
// LOZ5I3I4 passive CRSF mirror. The radio task only makes a bounded SPSC copy.
#pragma once
#include <stdint.h>
#include <string.h>
namespace loz {
struct AirPacket { uint32_t tick; uint8_t kind,size,data[16]; };
class AirInbox {
  AirPacket q[32]{};
  uint8_t head=0,tail=0;
public:
  void accept(const uint8_t* p,int n,uint32_t now){
    if(!p||n<5||n>64||int(p[1])+2!=n)return;
    const auto id=p[2];
    if(!((id==0x14&&n==14)||(id==0x08&&n==12)||(id==0x21&&n>=5)||
         (id==2&&n==19)||(id==0x1e&&n==10)||(id==7&&n==6)||
         (id==9&&n>=6&&n<=10)))return;
    uint8_t h=__atomic_load_n(&head,__ATOMIC_RELAXED),next=(h+1)&31;
    if(next==__atomic_load_n(&tail,__ATOMIC_ACQUIRE))return;
    auto& f=q[h];f.kind=id;f.tick=now;f.size=uint8_t(n>20?16:n-4);
    memcpy(f.data,p+3,f.size);
    __atomic_store_n(&head,next,__ATOMIC_RELEASE);
  }
  void drain(){__atomic_store_n(&tail,__atomic_load_n(&head,__ATOMIC_ACQUIRE),__ATOMIC_RELEASE);}
  bool pop(AirPacket& f){
    auto t=__atomic_load_n(&tail,__ATOMIC_RELAXED);
    if(t==__atomic_load_n(&head,__ATOMIC_ACQUIRE))return false;
    f=q[t];__atomic_store_n(&tail,uint8_t((t+1)&31),__ATOMIC_RELEASE);return true;
  }
};
extern AirInbox airInbox;
struct AirStats {
  static constexpr int none=-1000000;
  int lq=-1,rssi=0,rssi2=0,snr=none,txPower=-1,downlink=-1,rfMode=-1;
  int volts=-1,current=-1,mah=-1,percent=-1;
  int latitude=0,longitude=0,speed=-1,course=-1,altGps=none,sats=-1;
  int pitch=none,roll=none,yaw=none,baro=none,vario=none;
  int minLq=-1,minRssi=0,minVolts=-1,maxCurrent=-1,maxSpeed=-1;
  uint32_t linkTime=0,batTime=0,modeTime=0,gpsTime=0,poseTime=0,baroTime=0,varTime=0;
  bool hadLink=false,recorded=false;
  char mode[17]{};
  uint32_t lastRecord=0,session=0;
  uint8_t timeline[60]{},count=0;
  // The RF producer may advance a tick after the UI sampled its clock.
  // Allow a bounded sampling skew without accepting stale packets at wrap.
  static uint32_t age(uint32_t now,uint32_t stamp){
    return stamp-now<=4u?0u:now-stamp;
  }
  bool linked(uint32_t now)const{return lq>0&&age(now,linkTime)<=95;}
  void clearLink(){
    if(lq>0)session++;
    lq=-1;rssi=rssi2=0;snr=none;txPower=downlink=rfMode=-1;
    mode[0]=0;clearPower();clearGps();roll=pitch=yaw=baro=vario=none;
  }
  void clearPower(){volts=current=mah=percent=-1;}
  void clearGps(){latitude=longitude=0;sats=speed=course=-1;altGps=none;}
  void reset(){*this=AirStats{};}
  void resetStats(){minLq=minVolts=maxCurrent=maxSpeed=-1;minRssi=0;recorded=false;count=0;}
  static uint16_t be16(const uint8_t*p){return (uint16_t(p[0])<<8)|p[1];}
  static int32_t be32(const uint8_t*p){return int32_t(uint32_t(be16(p))<<16|be16(p+2));}
  static bool coordOK(int32_t lat,int32_t lon){
    return lat>=-900000000&&lat<=900000000&&lon>=-1800000000&&lon<=1800000000;
  }
  void update(AirInbox& in,uint32_t now,bool enabled){
    if(!enabled){in.drain();clearLink();}
    AirPacket f;
    for(unsigned i=0;enabled&&i<24&&in.pop(f);i++){
      const auto p=f.data;
      if(f.kind==0x14){
        if(age(now,f.tick)>95||!p[2]||p[2]>100){clearLink();continue;}
        if(lq>0&&f.tick-linkTime>95)clearLink();
        lq=p[2];int v=p[p[4]==1?1:0],v2=p[p[4]==1?0:1];
        rssi=v&&v<255?-v:0;rssi2=v2&&v2<255?-v2:0;
        snr=int8_t(p[3]);rfMode=p[5];txPower=p[6];downlink=p[8]<=100?p[8]:-1;
        hadLink=true;linkTime=f.tick;continue;
      }
      if(!linked(f.tick)||age(now,f.tick)>300)continue; // reject pre-link and stale data
      if(f.kind==8){
        int v=be16(p),a=be16(p+2),c=(int(p[4])<<16)|be16(p+5);
        volts=v&&v<65535?v:-1;current=a<65535?a:-1;mah=c<16777215?c:-1;
        percent=p[7]<=100?p[7]:-1;batTime=f.tick;
      }else if(f.kind==0x21){
        unsigned i=0;for(;i<f.size&&p[i];i++)mode[i]=p[i]>=32&&p[i]<=126?char(p[i]):'?';
        mode[i]=0;modeTime=f.tick;
      }else if(f.kind==2){
        clearGps();gpsTime=f.tick;
        int lat=be32(p),lon=be32(p+4);
        sats=p[14]<255?p[14]:-1;
        if(sats>0&&coordOK(lat,lon)){
          latitude=lat;longitude=lon;
          speed=be16(p+8)<65535?be16(p+8):-1;
          course=be16(p+10)<36000?be16(p+10):-1;
          altGps=be16(p+12)<65535?int(be16(p+12))-1000:none;
        }
      }else if(f.kind==0x1e){
        const int x=int16_t(be16(p)),y=int16_t(be16(p+2)),z=int16_t(be16(p+4));
        pitch=x>=-31500&&x<=31500?x*573/10000:none;
        roll=y>=-31500&&y<=31500?y*573/10000:none;
        yaw=z>=-31500&&z<=31500?z*573/10000:none;
        poseTime=f.tick;
      }else if(f.kind==7){
        vario=int16_t(be16(p));varTime=f.tick;
      }else if(f.kind==9){
        int v=be16(p);
        baro=v==65535?none:(v&32768)?(v&32767)*10:v-10000;baroTime=f.tick;
        if(f.size==4){vario=int16_t(be16(p+2));varTime=f.tick;}
      }
    }
    if(!linked(now))clearLink();
    if(age(now,batTime)>220)clearPower();
    if(age(now,modeTime)>300)mode[0]=0;
    if(age(now,gpsTime)>300)clearGps();
    if(age(now,poseTime)>110)roll=pitch=yaw=none;
    if(age(now,baroTime)>220)baro=none;
    if(age(now,varTime)>220)vario=none;
    if(lq>0&&(minLq<0||lq<minLq))minLq=lq;
    if(rssi<minRssi)minRssi=rssi;
    if(volts>0&&(minVolts<0||volts<minVolts))minVolts=volts;
    if(current>maxCurrent)maxCurrent=current;
    if(speed>maxSpeed)maxSpeed=speed;
    uint32_t elapsed=now-lastRecord;
    if(!recorded||elapsed>=100){
      uint32_t n=recorded?elapsed/100:1;
      if(n>=60){n=60;count=0;}
      for(unsigned i=0;i<n;i++){
        if(count==60)memmove(timeline,timeline+1,59);else count++;
        timeline[count-1]=(i+1<n||lq<0)?255:uint8_t(lq);
      }
      lastRecord=recorded?now-elapsed%100:now;recorded=true;
    }
  }
};
}
