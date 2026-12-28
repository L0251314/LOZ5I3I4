// SPDX-License-Identifier: GPL-2.0-or-later
// MSP over CRSF. One outstanding command, fixed queues, no hardware access here.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>

namespace loz {
struct Frame {
  uint8_t n;
  uint8_t bytes[58];
};

// Single producer (internal module) and single consumer (UI), no allocation.
class Inbox {
  Frame ring[32]{};
  uint8_t head=0,tail=0;
public:
  void accept(const uint8_t* packet, int len) {
    if (!packet || len<7 || len>64 || packet[1]+2!=len || packet[2]!=0x7b ||
        packet[3]!=0xea || packet[4]!=0xc8) return;
    uint8_t h=__atomic_load_n(&head,__ATOMIC_RELAXED);
    uint8_t next=(h+1)&31;
    if (next==__atomic_load_n(&tail,__ATOMIC_ACQUIRE)) return;
    ring[h].n=len-6;
    memcpy(ring[h].bytes,packet+5,len-6);
    __atomic_store_n(&head,next,__ATOMIC_RELEASE);
  }
  void drain() {
    __atomic_store_n(&tail,__atomic_load_n(&head,__ATOMIC_ACQUIRE),__ATOMIC_RELEASE);
  }
  bool pop(Frame& f) {
    uint8_t t=__atomic_load_n(&tail,__ATOMIC_RELAXED);
    if(t==__atomic_load_n(&head,__ATOMIC_ACQUIRE))return false;
    f=ring[t];__atomic_store_n(&tail,uint8_t((t+1)&31),__ATOMIC_RELEASE);
    return true;
  }
};
extern Inbox replies;


inline uint16_t u16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
inline uint32_t u32(const uint8_t* p){return u16(p)|(uint32_t(u16(p+2))<<16);}
inline void put16(uint8_t* p,unsigned v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline void put32(uint8_t* p,uint32_t v){put16(p,v);put16(p+2,v>>16);}

struct Block {
  static constexpr unsigned limit=512;
  uint8_t p[limit]{};
  uint16_t n=0;
  uint32_t stamp=0;
  enum State:uint8_t {Empty,OK,Refused,Expired,Broken,Partial} state=Empty;
  bool has(int offset,int width=1) const {
    return offset>=0 && width>0 && width<=int(limit) && offset<=int(n)-width;
  }
  int b(int pos)const{return has(pos)?p[pos]:0;}
  int w(int pos)const{return has(pos,2)?u16(p+pos):0;}
  uint32_t d(int pos)const{return has(pos,4)?u32(p+pos):0;}
  int s(int pos)const{return int16_t(w(pos));}
  int val(int pos,int width=1)const{return width==1?b(pos):width==2?w(pos):int(d(pos));}
  bool same(const Block& a)const{return n==a.n && n && !memcmp(p,a.p,n);}
  void clear(State s=Empty){state=s;stamp=n=0;}
  void copy(const Block& src){
    n=src.n;state=src.state;stamp=src.stamp;
    if(n)memcpy(p,src.p,n);
  }
  void str(char* out,unsigned cap,int offset=0,int length=512)const{
    if(!cap)return;
    unsigned i=0;
    for(;i+1<cap&&int(i)<length&&has(offset+int(i));i++){
      const unsigned c=p[offset+i];
      if(!c)break;
      out[i]=c>=32&&c<127?char(c):'?';
    }
    out[i]=0;
  }
};

// Keys above 189 are local indices. Only explicitly mapped requests reach the wire.
// The 11..31 cache slots are local names for individual MSP2 settings.
// The number in a slot is never used as an MSP command.
enum Extra:uint8_t {
  TextPort=6,RangePort,FlowPort,CameraPort,GimbalPort=246,TextSpeed=248,
  RxPort=11,GpsPort,VtxPort,OsdPort,EscPort,MspA,MspB,MspC,
  TeleA,TeleB,TeleC,ProtoA,ProtoB,ProtoC,SpeedA,SpeedB,SpeedC,
  GpsBaud,MspSpeedA,MspSpeedB,MspSpeedC,
  PortsV2=190, Reorder, VtxLive, OsdWarning, LedOptions, ActiveSensors, Flow,
  Mcu, ActiveGyro, PowerProfile, Pilot, Craft, PidTitle, RateTitle, Release,
  PowerTitle, Msg0,Msg1,Msg2,Msg3,
  Band1=210, Band8=217, Power1=218, Power8=225,
  Cli1=226, CliLast=237, CustomInfo=239,CustomGet=241,Info2=243,Info3=244,Info4=245
};
inline bool metaQuery(int i){return i==CustomInfo||(i>=Info2&&i<=Info4);}
inline bool portSetting(int i){return (i>=RxPort&&i<=MspSpeedC)||
  (i>=TextPort&&i<=CameraPort)||i==GimbalPort||i==TextSpeed;}
inline const char* settingName(int i){
  static const char* const portKeys[]={"rx_uart","gps_uart","vtx_uart","osd_uart","esc_sensor_uart",
    "msp_1_uart","msp_2_uart","msp_3_uart","telemetry_1_uart","telemetry_2_uart","telemetry_3_uart",
    "telemetry_1_protocol","telemetry_2_protocol","telemetry_3_protocol","telemetry_1_baud",
    "telemetry_2_baud","telemetry_3_baud","gps_baud","msp_1_baud","msp_2_baud","msp_3_baud"};
  if(i>=RxPort&&i<=MspSpeedC)return portKeys[i-RxPort];
  if(i==TextPort)return "osd_custom_text_uart";
  if(i==RangePort)return "rangefinder_uart";
  if(i==FlowPort)return "opticalflow_uart";
  if(i==CameraPort)return "rcdevice_uart";
  if(i==GimbalPort)return "gimbal_uart";
  if(i==TextSpeed)return "osd_custom_text_baud";
  static const char* const keys[]={"motor_pwm_protocol","gyro_lpf1_type","gyro_lpf1_static_hz",
    "dyn_notch_count","rpm_filter_harmonics","dterm_lpf1_type","simplified_pids_mode",
    "motor_output_limit","serialrx_provider","osd_displayport_device","failsafe_procedure","vtx_power"};
  return i>=Cli1&&i<=CliLast?keys[i-Cli1]:"";
}
inline bool validKey(const char* s){
  if(!s||!*s)return false;
  unsigned n=0;
  for(;*s;s++,n++)if(n>=40||!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||*s=='_'))return false;
  return true;
}
inline int readCode(int k,int api){
  switch(k){
    case 1:case 2:case 3:case 4:case 5:case 10:case 32:case 34:case 36:case 38:
    case 40:case 42:case 44:case 46:case 48:case 50:case 52:case 54:case 56:
    case 58:case 61:case 64:case 75:case 77:case 82:case 84:case 88:case 90:
    case 92:case 94:case 96:case 102:case 103:case 104:case 105:case 106:case 107:
    case 108:case 109:case 110:case 111:case 112:case 116:case 117:case 119:
    case 120:case 121:case 122:case 124:case 125:case 126:case 127:case 128:case 129:
    case 130:case 131:case 132:case 133:case 134:case 135:case 136:case 139:case 140:
    case 145:case 150:case 160:case 164:case 166:case 180:case 184:case 189:case 238:
    case 240:case 242:case 247:case 254:return k;
    case 167:case 169:case 170:return api>=47?k:0;
    case PortsV2:return 0x1009;
    case Reorder:return 0x3001;
    case VtxLive:return 0x3004;
    case OsdWarning:return api>=45?0x3005:0;
    case LedOptions:return api>=46?0x3008:0;
    case ActiveSensors:return api>=46?0x300a:0;
    case Flow:return 0;
    case Mcu:return api>=47?0x300c:0;
    case ActiveGyro:return api>=47?0x300d:0;
    case PowerProfile:return api>=48?0x300e:0;
    default:
      if(k>=Pilot&&k<=PowerTitle)return api>=45&&(k!=PowerTitle||api>=48)?0x3006:0;
      if(k>=Msg0&&k<=Msg3)return api>=47?0x3006:0;
      if(k>=Band1&&k<=Band8)return 137;
      if(k>=Power1&&k<=Power8)return 138;
      if(metaQuery(k))return api>=49?0x3011:0;
      if(k==CustomGet||portSetting(k)||(k>=Cli1&&k<=CliLast))return api>=49?0x3010:0;
      return 0;
  }
}

struct Port {
  virtual bool online()=0;
  virtual bool groundAllowed()const{return true;}
  virtual bool canWrite()=0;
  virtual int txState()const{return 0;}
  virtual void cancelPending(){}
  virtual bool sendRequest(const uint8_t* p,uint8_t n,bool write)=0;
protected:
  ~Port()=default;
};

// A state machine, never a spin wait. Time is in 10 ms ticks, unsigned for wraparound.
class Wire {
  uint8_t tx[80]{},len=0,pos=0,seq=0,next=0;
  bool receiving=false,isV2=false,write=false;
  uint16_t expected=0;
  uint32_t beginAt=0,progressAt=0;
  Port& port;
  Inbox& box;

  bool receive(const Frame& f){
    const auto* p=f.bytes;
    if(f.n<1)return false;
    const auto flags=p[0];
    if((flags&0x60)!=(isV2?0x40:0x20))return false;
    int header=1;
    if(flags&0x10){
      if(isV2){
        if(f.n<6||u16(p+2)!=command)return false;
        expected=u16(p+4);header=6;
      }else{
        if(f.n<3||p[2]!=command)return false;
        expected=p[1];header=3;
        if(expected==255){
          if(f.n<5){result=Broken;return false;}
          expected=u16(p+3);header=5;
        }
      }
      if(flags&0x80){result=Refused;return false;}
      if(receiving||expected>Block::limit){result=Broken;return false;}
      receiving=true;out.n=0;
    }else{
      if(!receiving)return false;
      if((flags&15)!=next||(flags&0x80)){result=Broken;return false;}
    }
    int avail=f.n-header;
    if(avail<=0&&expected>out.n){result=Broken;return false;}
    if(avail>expected-out.n)avail=expected-out.n; // transport padding
    if(avail)memcpy(out.p+out.n,p+header,avail);
    out.n+=avail;next=(flags+1)&15;
    if(out.n==expected){out.state=Block::OK;result=Ready;}
    return true;
  }
  bool start(unsigned code,const uint8_t* data,unsigned size,bool set,uint32_t now){
    if(!code||code>0xffff||size>70||(size&&!data)||result==Busy)return false;
    isV2=code>254;write=set;
    unsigned pre=isV2?5:2;
    if(isV2){tx[0]=0;put16(tx+1,code);put16(tx+3,size);}
    else {tx[0]=uint8_t(size);tx[1]=uint8_t(code);}
    if(size)memcpy(tx+pre,data,size);
    // The tunnel carries an outer CRSF CRC. BF consumes exactly the advertised
    // MSP length. Do not send an extra fragment consisting only of a checksum.
    len=pre+size;
    if(!isV2 && len%7){
      uint8_t sum=0;
      for(unsigned j=0;j<len;j++)sum^=tx[j];
      tx[len++]=sum; // BF radio convention, ignored by MSP over telemetry v1
    }
    pos=0;command=code;beginAt=progressAt=now;
    box.drain();out.clear();receiving=false;result=Busy;
    return true;
  }
  friend class Reader;
public:
  enum Result:uint8_t {Idle,Busy,Ready,Refused,Timeout,Broken,Offline,Locked};
  uint16_t command=0;
  Result result=Idle;
  Block out;
  uint32_t sent=0,got=0,failures=0,rtt=0;
  Wire(Port& p,Inbox& b):port(p),box(b){}
  void cancel(){port.cancelPending();box.drain();write=false;pos=len=0;result=Idle;command=0;out.clear();}
  bool touched()const{return write&&pos>0;}
  bool transmitting()const{return pos<len;}
  bool request(int key,int api,const char* cli,uint32_t now,unsigned offset=0){
    uint8_t arg=0;
    int code=readCode(key,api);
    if(!code)return false;
    if(code==0x3011){
      if(!validKey(cli)||offset>2040)return false;
      uint8_t argName[43]{};
      unsigned n=strlen(cli);memcpy(argName,cli,n);put16(argName+n+1,offset);
      return start(code,argName,n+3,false,now);
    }
    if(code==0x3010){
      auto s=key==CustomGet?cli:settingName(key);
      return validKey(s)&&start(code,(const uint8_t*)s,strlen(s),false,now);
    }
    if(code==137)arg=key-Band1+1;
    if(code==138)arg=key-Power1+1;
    if(code==0x3006){
      static const uint8_t textType[]={1,2,3,4,6,11,7,8,9,10};
      arg=textType[key-Pilot];
    }
    return start(code,&arg,arg?1:0,false,now);
  }
  Result tick(uint32_t now){
    if(result!=Busy)return result;
    const auto pending=port.txState();
    if(!port.online())result=Offline;
    else if(now-beginAt>(command==250?900u:650u)||now-progressAt>(command==250?750u:260u))result=Timeout;
    else if(pending<0)result=Timeout;
    else if(pending>0)return result;
    else if(pos<len){
      if(write&&!port.canWrite())result=Locked;
      else{
        uint8_t n=len-pos;if(n>7)n=7;
        uint8_t part[8];
        part[0]=(isV2?0x40:0x20)|(pos==0?0x10:0)|seq;
        memcpy(part+1,tx+pos,n);
        if(port.sendRequest(part,n+1,write)){
          seq=(seq+1)&15;pos+=n;progressAt=now;
          if(pos==len)sent++;
        }
      }
    }else{
      Frame f;
      for(int i=0;i<6&&result==Busy&&box.pop(f);i++)
        if(receive(f))progressAt=now;
    }
    if(result==Ready){got++;rtt=now-beginAt;out.stamp=now;}
    else if(result!=Busy)failures++;
    return result;
  }
};

// Only accepted versions are decoded. Unrecognised pairs retain identification
// information, but no tuning payloads are interpreted and no writes are possible.
inline bool supportedFirmware(const Block& api,const Block& v){
  if(api.n!=3||api.b(0)!=0||api.b(1)!=1||v.n<3)return false;
  if(v.n>3&&v.b(3)+4!=v.n)return false;
  switch(api.b(2)){
    case 45:case 46:return v.n==3&&v.b(0)==4&&v.b(1)==api.b(2)-41;
    case 47:return v.b(0)==25&&v.b(1)==12;
    case 48:return v.b(0)==26&&v.b(1)==6;
    case 49:return v.b(0)==26&&v.b(1)==12;
    default:return false;
  }
}
inline bool validUid(const Block& b){
  if(b.n!=12)return false;
  uint8_t a=0,z=255;
  for(unsigned i=0;i<12;i++){a|=b.p[i];z&=b.p[i];}
  return a&&z!=255;
}
struct Status {
  bool valid=false,armed=false,reboot=false;
  int pid=0,rate=0,power=0,profileCount=0,rateCount=0,powerCount=0;
  int cpu=0,cycle=0,errors=0,sensors=0,temp=-1000,flagCount=0;
  uint32_t disabled=0;
  bool parse(int api,const Block& b,const Block& ids){
    valid=false;
    if(api<45||api>49||!ids.n||ids.b(0)!=0||b.n<22||(b.b(15)&240))return false;
    const int x=b.b(15);
    if(b.n!=x+(api==45?22:api==46?24:api==47?25:27))return false;
    if(ids.n>32+8*x)return false;
    pid=b.b(10);rate=b.b(14);power=api>=48?b.b(26+x):0;
    // BF 4.4 and 4.5 common_pre.h fix CONTROL_RATE_PROFILE_COUNT at 4.
    profileCount=b.b(13);rateCount=api>=47?b.b(24+x):4;
    powerCount=api>=48?b.b(25+x):1;
    flagCount=b.b(16+x);
    if(profileCount>12||rateCount>12||powerCount>12||pid>=profileCount||
       rate>=rateCount||power>=powerCount||flagCount<1||flagCount>32)return false;
    cpu=b.w(11);cycle=b.w(0);errors=b.w(2);sensors=b.w(4);
    temp=api>=46?b.s(22+x):-1000;
    disabled=b.d(17+x);armed=b.b(6)&1;reboot=b.b(21+x)&1;
    valid=true;return true;
  }
  int groups(int kind)const{return kind==0?profileCount:kind==1?rateCount:kind==2?powerCount:0;}
  int selected(int kind)const{return kind==0?pid:kind==1?rate:kind==2?power:-1;}
  bool select(int kind,int target){
    if(!valid||armed||reboot||target<0||target>=groups(kind)||target==selected(kind))return false;
    if(kind==0)pid=target;else if(kind==1)rate=target;else power=target;
    return true;
  }
  bool sameProfiles(const Status& a)const{
    return valid&&a.valid&&pid==a.pid&&rate==a.rate&&power==a.power&&
      profileCount==a.profileCount&&rateCount==a.rateCount&&powerCount==a.powerCount;
  }
};
inline bool boxOn(const Block& b,int i){
  if(i<0)return false;
  const int a=i<32?6+i/8:16+(i-32)/8;
  return (i<32||a<16+(b.b(15)&15))&&(b.b(a)&(1<<(i%8)));
}
inline int osdX(uint16_t v){return (v&31)|((v>>5)&32);}
inline int osdY(uint16_t v){return (v>>5)&31;}
inline uint16_t osdMove(uint16_t v,int x,int y){
  return uint16_t((v&0xf800)|(x&31)|((x&32)<<5)|((y&31)<<5));
}

struct OsdInfo {
  int items=0,stats=0,statsAt=0,timerAt=0,timers=0,alerts=0,tail=0,profiles=0,profile=0;
  bool parse(const Block& a){
    if(a.n<12||!(a.b(0)&1))return false;
    items=a.b(7);
    if(items<=0||items>128)return false;
    statsAt=10+items*2;stats=a.b(statsAt);
    if(stats>32||!a.has(statsAt))return false;
    timerAt=statsAt+1+stats;timers=a.b(timerAt);
    if(timers>4||!a.has(timerAt))return false;
    alerts=timerAt+1+2*timers;
    if(!a.has(alerts,9))return false;
    tail=alerts+7;
    profiles=a.b(tail);profile=a.b(tail+1);
    return profiles>0&&profiles<=3&&profile>0&&profile<=profiles;
  }
};
inline int statsIndex(const Block& a){return 10+2*a.b(7);}
inline bool vtxBandOK(const Block& band,int index){
  int n=band.b(1);
  return band.b(0)==index && n>0 && n<=16 && band.b(4+n)>0 &&
    band.b(4+n)<=8 && band.n==5+n+2*band.b(4+n);
}
inline int tableFrequency(const Block* all,int band,int channel){
  if(band<1||band>8||channel<1||channel>8)return 0;
  const auto& a=all[Band1+band-1];
  if(!vtxBandOK(a,band)||channel>a.b(4+a.b(1)))return 0;
  return a.w(5+a.b(1)+(channel-1)*2);
}
inline bool isNameKey(int k){return (k>=Pilot&&k<=RateTitle)||k==PowerTitle||(k>=Msg0&&k<=Msg3);}
inline int nameLimit(int k){return k==Craft||k==Pilot||(k>=Msg0&&k<=Msg3)?16:8;}
inline bool goodRead(int k,const Block& b){
  if(k>=Pilot&&k<=Msg3){
    static const int tags[]={1,2,3,4,6,11,7,8,9,10};
    return b.n>=2&&b.b(0)==tags[k-Pilot]&&b.n==b.b(1)+2;
  }
  if(k>=Band1&&k<=Band8)return vtxBandOK(b,k-Band1+1);
  if(k>=Power1&&k<=Power8)return b.b(0)==k-Power1+1&&b.n==4+b.b(3);
  if(k==34)return b.n>=4&&b.n<=160&&!(b.n%4);
  if(k==238)return b.b(0)>0&&b.b(0)<=40&&b.n==1+3*b.b(0);
  if(k==PortsV2)return b.b(0)>0&&b.b(0)<=32&&b.n==1+9*b.b(0);
  if(k==54)return b.n>=7&&!(b.n%7);
  if(k==105)return b.n>=8&&b.n<=64&&!(b.n%2);
  return b.n>0;
}
inline int numAdjustmentBytes(int api){return api>=48?10:6;}

struct Param {
  uint8_t key=0;uint16_t off=0;
  uint8_t part=0;
  Param()=default;
  Param(int k,int o,int t=0):key(uint8_t(k)),off(uint16_t(o)),part(uint8_t(t)){}
};
struct Limits {
  int lo=0,hi=0,width=0;
  Limits()=default;
  Limits(int l,int h,int w=1):lo(l),hi(h),width(w){}
  bool ok(int v)const{return width&&lo<=v&&v<=hi;}
};

#include "loz_routes.inl"
#include "loz_settings.inl"
#include "loz_fields.inl"
#include "loz_legacy.inl"

// Scalar edits use a fixed, versioned schema. Multi-field records and named
// settings have separate validators and cannot enter via arbitrary offsets.
inline Limits limits(Param e,int api,const Block& a,const Block* all){
  int o=e.off,t=e.part;
  if(api<45||api>49||!a.has(o))return {};
  if(t&&e.key!=84&&e.key!=48&&e.key!=36&&e.key!=184)return {};
  switch(e.key){
    case 112:
      if(a.n!=15)break;
      if(o<9||o==12)return {0,250};
      if(o==9)return {0,200};
      if(o==10)return {0,api==45?200:100};
      if(o==11)return {api==45?0:10,200};
      break;
    case 111:
      if(a.n!=(api>=47?24:23)||a.b(22)>4)break;
      if(o==0||o==11||o==12){
        const int hi[]={255,200,255,200,255};
        return {1,hi[a.b(22)]};
      }
      if(o==1||o==10||o==13||o==6||o==7||o==23)return {0,100};
      if(o>=2&&o<=4){
        const int hi[]={100,255,99,200,200};
        return {0,hi[a.b(22)]};
      }
      if(o==14)return {0,2};
      if(o==22)return {0,4};
      if(o==15)return {25,100};
      if(o==16||o==18||o==20)return {100,1998,2};
      break;
    case 94:
      if(a.n!=61)break;
      switch(o){
        case 8:case 30:case 42:case 58:return {0,100};
        case 55:case 56:return {0,150};
        case 13:case 15:return {0,500,2};
        case 17:return {10,api==45?90:api==46?85:80};
        case 31:return {10,80};
        case 21:return {0,250,2};
        case 25:case 28:case 57:return {0,1};
        case 27:return {0,4};
        case 32:case 34:case 36:return {0,1000,2};
        case 39:case 40:case 41:{
          if(all[112].n!=15)break;
          int d=all[112].b(2+3*(o-39));
          if(api<47)return d?Limits(0,d):Limits();
          return {0,250};
        }
        case 43:return {0,200};
        case 53:return {0,api==45?150:200};
        case 46:return {1,50};
        case 47:return {25,100};
        case 49:return {0,200};
        case 50:return {0,3};
        case 51:return {0,95};
        case 52:return {0,50};
        case 54:return {0,20};
        case 59:return {1000,2000,2};
      }
      break;
    case 92:
      if(a.n!=(api>=48?56:49))break;
      switch(o){
        case 3:return {0,500,2};
        case 1:case 20:case 22:case 26:return {0,1000,2};
        case 5:case 9:case 13:
          if(a.w(o)&&a.w(o+2))return {a.w(o+2)+1,1000,2};
          break;
        case 7:case 11:case 15:
          if(a.w(o)&&a.w(o-2))return {1,a.w(o-2)-1,2};
          break;
        case 17:case 24:case 25:case 28:return {0,3};
        case 29:case 33:
          if(a.w(o)&&a.w(o+2))return {20,a.w(o+2),2};
          break;
        case 31:case 35:
          if(a.w(o)&&a.w(o-2))return {a.w(o-2),1000,2};
          break;
        case 39:if(a.b(48))return {1,1000,2};break;
        case 41:if(a.b(48))return {20,a.w(45)>250?250:a.w(45)-1,2};break;
        case 43:if(a.b(43))return {1,3};break;
        case 44:if(a.b(43))return {30,200};break;
        case 45:if(a.b(48))return {a.w(41)<200?200:a.w(41)+1,1000,2};break;
        case 47:return {0,10};
        case 48:if(a.b(48))return {1,5};break;
        case 49:if(a.b(43))return {0,250,2};break;
        case 51:if(a.b(43))return {250,3000,2};break;
        case 53:case 54:case 55:if(a.b(43))return {0,100};break;
      }
      break;
    case 32:
      if(a.n!=13)break;
      if(o==3)return {0,20000,2};
      if(o==7)return {250,a.w(11),2};
      if(o==9)return {a.w(11),450,2};
      if(o==11)return {a.w(7),a.w(9),2};
      break;
    case 36: // maskable features with no RF, arming or motor effects
      if(a.n==4&&!o&&featureBit(t,api))return {0,1,4};
      break;
    case 88:{
      if(a.n!=15||(a.b(0)!=3&&a.b(0)!=4)||!a.b(7)||!a.b(11)||
        a.b(12)<1||a.b(12)>8||a.b(13)<1||a.b(13)>8||
        !a.b(1)||a.b(1)>a.b(12)||!a.b(2)||a.b(2)>a.b(13)||
        !a.w(5)||tableFrequency(all,a.b(1),a.b(2))!=a.w(5))break;
      if(o==1&&a.b(12)>1)return {1,a.b(12)};
      if(o==2&&a.b(13)>1)return {1,a.b(13)};
      if((o==3||o==8)&&vtxLevels(all)){
        if(o==3&&a.b(14)>1)return {1,a.b(14)};
        if(o==8)return {0,2};
      }
      break;
    }
    case 125:
      if(a.n!=5)break;
      if(o==0)return {0,32};
      if(o==1)return {0,100};
      if(o==2&&api>=47)return {0,50};
      break;
    case 50:if(a.n==1&&!o)return {0,16};break;
    case 184:
      if(a.n==9&&o==4&&!t)return {1,5};
      if(a.n==9&&o==0&&beeperBit(t))return {0,1,4};
      if(a.n==9&&o==5&&t==9)return {0,1,4};
      break;
    case 46:
      if(a.n==64){
        if(o%4==0)return {0,359,2};
        if(o%4>=2)return {0,255};
      }
      break;
    case 48:
      if(a.n>=6&&a.n%4==2&&o%4==0&&o<a.n-2&&a.d(o)&&t>=1&&t<=3)return {0,15,4};
      break;
    case 84:{
      const int cnt=a.b(7),j=statsIndex(a);
      OsdInfo info;
      if(!info.parse(a)||cnt>99)break;
      if(t>=12)return osdTailLimits(info,a,api,o,t);
      if(t==8){
        // Global writes send only the ten-byte mandatory prefix. Do not
        // round-trip unknown unit modes or out-of-range neighbouring fields.
        if(a.b(1)>3||a.b(2)>2||a.b(3)>100||a.w(4)>20000||a.w(8)>10000)break;
        if(o==2&&a.b(2)<2)return {0,1};
        if(o==3)return {0,100};
        if(o==4)return {0,20000,2};
        if(o==8)return {0,10000,2};
        break;
      }
      if(t>=9&&t<=11){
        int delta=o-info.timerAt-1;
        int sources=api>=47?5:4;
        if(info.timers!=2||delta<0||(delta%2)||delta>=4||!a.has(o,2)||
           (a.b(o)&15)>=sources||(a.b(o)>>4)>2)break;
        if(t==9)return {0,sources-1,2};
        if(t==10)return {0,2,2};
        return {0,255,2};
      }
      if(o>=10&&o<j&&!(o%2)&&o!=10+2*44){
        const auto& screen=all[189];
        if(t>=3&&t<3+info.profiles)return {0,1,2};
        if(screen.n==2&&screen.b(0)&&screen.b(1)&&screen.b(0)<=64&&screen.b(1)<=32){
          if(t==7&&screen.b(0)>=10&&screen.b(1)>=5&&
             osdX(a.w(o))<screen.b(0)&&osdY(a.w(o))<screen.b(1))
            return {0,64*(screen.b(1)-1)+screen.b(0)-1,2};
          if(t==1)return {0,screen.b(0)-1,2};
          if(t==2)return {0,screen.b(1)-1,2};
        }
      }
      if(t==6&&o>j&&o!=j+13&&o!=j+14&&o<=j+a.b(j)&&a.has(j+1,a.b(j)))return {0,1};
      break;
    }
    case 34:{
      if(a.n%4||a.n>160)break;
      int mode=a.b(o&~3);
      if(!ModeRoute::validTable(all)||!ModeRoute::usableMode(all,mode)||!auxCount(all[105]))break;
      auto& extra=all[238];int j=1+3*(o/4);
      if(extra.n!=1+(a.n/4)*3||extra.b(0)!=a.n/4||extra.b(j)!=mode||extra.b(j+2))break;
      if(a.b((o&~3)+2)>=a.b((o&~3)+3))break;
      if(o%4==1)return {0,auxCount(all[105])-1};
      if(o%4==2)return {0,a.b(o+1)-1};
      if(o%4==3)return {a.b(o-1)+1,48};
      break;
    }
    case 52:{
      int stride=numAdjustmentBytes(api),i=o-o%stride;
      if(a.n%stride||a.n>stride*32||!a.b(i+4)||a.b(i+2)>=a.b(i+3))break;
      if((o-i==1||o-i==5)&&auxCount(all[105]))return {0,auxCount(all[105])-1};
      if(o-i==2)return {0,a.b(i+3)-1};
      if(o-i==3)return {a.b(i+2)+1,48};
      break;
    }
  }
  return extLimits(e,api,a);
}
inline int paramValue(const Block& a,Param e,int w,int api){
  int o=e.off,t=e.part;
  if(e.key==40||e.key==133||e.key==240)return a.s(o);
  if(e.key==120&&o%12==6)return int8_t(a.b(o));
  if(e.key==84){
    if(t>=32&&t<64)return (a.d(o)>>(t-32))&1;
    if(t==12&&w==2){OsdInfo info;if(info.parse(a)&&o==info.tail+7)return a.s(o);}
    if(t==9)return a.b(o)&15;
    if(t==10)return a.b(o)>>4;
    if(t==11)return a.b(o+1);
    if(t==7)return osdX(a.w(o))+64*osdY(a.w(o));
    if(t==1)return osdX(a.w(o));
    if(t==2)return osdY(a.w(o));
    if(t>=3&&t<=5)return (a.w(o)>>(8+t))&1;
  }
  if((e.key==36||e.key==184)&&t>0&&t<32)return int((a.d(o)>>t)&1);
  if(e.key==48&&t>0&&t<=3){
    const int shift[]={0,4,0,api>=46?22:18};return (a.d(o)>>shift[t])&15;
  }
  return a.val(o,w);
}

struct Change {
  Block original,desired,modeExtra;
  bool makeProfile(int kind,int target,int api,const Block* src,const Status& session){
    code=0;Status current;
    if(!current.parse(api,src[150],src[119])||!current.sameProfiles(session)||
        (kind==2&&api<48)||!current.select(kind,target))return false;
    field=Param(150,kind);original.copy(src[150]);desired.clear();
    code=210;len=1;data[0]=uint8_t(target|(kind==1?128:kind==2?64:0));
    return true;
  }
  bool makePair(const FilterPair& f,int api,const Block* src){
    code=0;
    if(f.check(api,src[92]))return false;
    original.copy(src[92]);desired.copy(original);field=Param(92,f.index);
    put16(desired.p+f.index,f.hz[0]);put16(desired.p+f.index+2,f.hz[1]);
    return full(93);
  }
  bool makeMode(const ModeRoute& r,int api,const Block* src){
    code=0;
    if(api<45||api>49||r.check(src))return false;
    original.copy(src[34]);desired.copy(original);modeExtra.copy(src[238]);
    field=Param(34,4*r.slot);code=35;len=7;r.encode(data);
    memcpy(desired.p+field.off,data+1,4);
    auto x=modeExtra.p+1+3*r.slot;x[0]=data[1];x[1]=data[5];x[2]=data[6];
    return true;
  }
  bool makeAdjustment(const AdjRoute& r,int api,const Block* src){
    code=0;
    if(api<45||api>49||r.check(src,api))return false;
    int step=numAdjustmentBytes(api),off=step*r.slot;
    field=Param(52,off);original.copy(src[52]);desired.copy(original);
    r.encode(desired.p+off,step);
    return slot(53,r.slot,step,off);
  }
  bool makePort(const PortRoute& r,int api,const Block* src){
    code=0;int move;
    const auto& a=src[PortsV2];
    if(r.check(api,a,move))return false;
    field=Param(PortsV2,1+9*r.index);original.copy(a);desired.copy(a);
    code=0x100a;len=move<0?10:19;data[0]=move<0?1:2;
    auto p=desired.p+field.off;
    put32(p+1,portChoices[r.choice].mask);
    for(int k=0;k<3;k++)p[5+k]=r.speed[k];
    memcpy(data+1,p,9);
    if(move>=0){
      p=desired.p+1+move*9;
      put32(p+1,u32(p+1)&1u); // keep the source MSP when moving DisplayPort
      memcpy(data+10,p,9);
    }
    return true;
  }
  Param field;
  unsigned code=0;
  uint8_t data[70]{},len=0;
  bool full(unsigned c){
    if(!desired.n||desired.n>sizeof(data))return false;
    code=c;len=desired.n;memcpy(data,desired.p,len);return true;
  }
  bool slot(unsigned c,int index,int size,int start){
    if(index<0||index>254||size<1||unsigned(size)>=sizeof(data)||!desired.has(start,size))return false;
    code=c;len=1+size;data[0]=index;memcpy(data+1,desired.p+start,size);return true;
  }
  bool makeNamed(const char* name,int value,int api,const Block* src,SettingSpec& spec){
    code=0;char v[48];
    if(api!=49||requireBlock(indexed49(name))||spec.parse(src,name)||spec.check(value,name,src)||!spec.format(value,v,sizeof(v)))return false;
    original.copy(src[CustomGet]);desired.copy(original);
    int n=snprintf((char*)desired.p,sizeof(desired.p),"%s = %s",name,v);
    if(n<=0||n>int(sizeof(data)))return false;
    desired.n=n;field=Param(CustomGet,0);
    return !desired.same(original)&&full(0x3010);
  }
  bool makeText(int k,const char* s,const Block* src){
    code=0;
    if(!isNameKey(k)||!s||!goodRead(k,src[k]))return false;
    int n=0;
    for(;s[n];n++)if(n>=nameLimit(k)||s[n]<32||s[n]>126)return false;
    field=Param(k,0);original.copy(src[k]);desired.copy(original);
    desired.n=2+n;desired.p[1]=n;memcpy(desired.p+2,s,n);
    return !desired.same(original)&&full(0x3007);
  }
  bool make(Param e,int v,int api,const Block* src){
    code=0;int k=e.key,o=e.off,t=e.part;
    auto& a=src[k];auto r=limits(e,api,a,src);
    if(!r.ok(v)||!a.has(o,r.width))return false;
    auto before=paramValue(a,e,r.width,api);
    if(before==v||!r.ok(before))return false;
    int axis=k==112&&o%3==2?o/3:k==94&&o>=39&&o<=41?o-39:-1;
    if(axis>=0&&axis<3){
      if(src[112].n!=15||src[94].n!=61)return false;
      int normal=k==112?v:src[112].b(2+axis*3);
      int extra=k==94?v:src[94].b(39+axis);
      if(extra&&((api<47&&extra>normal)||(api>=47&&extra<normal)))return false;
    }
    field=e;original.copy(a);desired.copy(a);
    auto p=desired.p+o;
    if(k==84&&t>=32&&t<64){
      const auto mask=uint32_t(1)<<(t-32);
      put32(p,(a.d(o)&~mask)|(v?mask:0u));
      put16(p-3,u16(p));
    }else if(k==84&&t>=9&&t<=11){
      if(t==9)*p=uint8_t((*p&0xf0)|v);
      if(t==10)*p=uint8_t((*p&15)|(v<<4));
      if(t==11)p[1]=uint8_t(v);
    }else if(k==84&&(t<6||t==7)){
      int word=a.w(o);
      if(t==7){
        int x=v&63,y=v>>6;
        if(x>=src[189].b(0)||y>=src[189].b(1))return false;
        word=osdMove(word,x,y);
      }
      else if(t==1)word=osdMove(word,v,osdY(word));
      else if(t==2)word=osdMove(word,osdX(word),v);
      else word=(word&~(1<<(8+t)))|(v<<(8+t));
      put16(p,word);
    }else if(k==48){
      const int shift[]={0,4,0,api>=46?22:18};
      const int s=shift[t];
      put32(p,(a.d(o)&~(15u<<s))|(uint32_t(v)<<s));
    }else if((k==36||k==184)&&t){
      put32(p,(a.d(o)&~(1u<<t))|(uint32_t(v)<<t));
    }else if(r.width==2)put16(p,v);
    else if(r.width==1)*p=v;
    else return false;
    switch(k){
      case 32:
        if(o>=7)desired.p[(o-7)/2]=(v+5)/10;
        if(desired.w(7)>desired.w(11)||desired.w(11)>desired.w(9)||
           desired.w(7)<200||desired.w(9)>500)return false;
        return full(33);
      case 34:{
        ModeRoute r;
        if(!r.load(src,o/4))return false;
        if(o%4==1)r.aux=v;
        if(o%4==2)r.low=v;
        if(o%4==3)r.high=v;
        return makeMode(r,api,src);
      }
      case 36:return full(37);
      case 40:case 56:{
        int i=meterRow(a,k,o);if(i<0)return false;
        code=k==56?57:41;len=k==56?4:5;data[0]=a.b(i);
        memcpy(data+1,desired.p+i+2,len-1);return true;
      }
      case 44:{
        // Send only complete prefix groups. No UID, model ID or trailing data.
        code=45;len=o==22?23:o<=27?29:o==30?31:32;
        memcpy(data,desired.p,len);return true;
      }
      case 46:return full(47);
      case 48:return slot(49,o/4,4,o);
      case 50:return full(51);
      case 52:{
        int n=numAdjustmentBytes(api);
        AdjRoute r;if(!r.load(src,api,o/n))return false;
        if(o%n==1)r.control=v;
        if(o%n==2)r.low=v;
        if(o%n==3)r.high=v;
        if(o%n==5)r.source=v;
        return makeAdjustment(r,api,src);
      }
      case 84:{
        code=85;len=4;
        if(t==12||t>=32){
          OsdInfo info;if(!info.parse(desired))return false;
          int f=info.tail;
          data[0]=0xff;memcpy(data+1,desired.p+1,5);data[6]=data[7]=0;
          put16(data+8,desired.w(8));put16(data+10,desired.w(info.alerts));
          put32(data+12,desired.d(info.alerts+3));len=16;
          if(t==12){
            len=o==f+1?17:o==f+2?18:o<=f+4?20:o==f+5?22:24;
            if(!desired.has(f+1,len-16))return false;
            memcpy(data+16,desired.p+f+1,len-16);
          }
          return true;
        }
        if(t==8){
          data[0]=0xff;len=10;
          memcpy(data+1,desired.p+1,5);data[6]=data[7]=0;
          put16(data+8,desired.w(8));
          return true;
        }
        if(t>=9&&t<=11){
          OsdInfo info;if(!info.parse(a))return false;
          data[0]=0xfe;data[1]=(o-info.timerAt-1)/2;put16(data+2,desired.w(o));return true;
        }
        bool stats=t==6;
        data[0]=stats?o-statsIndex(a)-1:(o-10)/2;
        put16(data+1,stats?v:desired.w(o));data[3]=stats?0:1;
        return true;
      }
      case 88:{
        int band=desired.b(1),channel=desired.b(2);
        int f=tableFrequency(src,band,channel);
        if(!f)return false;
        put16(desired.p+5,f);
        code=89;len=2;put16(data,(band-1)*8+channel-1);
        if(o==3||o==8){
          if(!vtxLevels(src))return false;
          // Table index only, preserving the checked, inactive Pit state.
          data[2]=desired.b(3);data[3]=a.b(4);len=4;
          if(o==8){data[4]=desired.b(8);len=5;}
        }
        return true;
      }
      case 92:
        if(o==20)desired.p[0]=uint8_t(v);
        return full(93);
      case 94:return full(95);
      case 111:
        if(o==22){
          const int axisFields[]={0,2,3,4,11,12};
          for(int i:axisFields)if(!limits(Param(111,i),api,desired,src).ok(desired.b(i)))return false;
        }
        return full(204);
      case 112:return full(202);
      case 120:return slot(212,o/12,12,o/12*12);
      case 125:return full(218);
      case 127:
        code=221;len=3;memcpy(data,desired.p+o-2,3);return true;
      case 131:
        code=222;len=o==10?10:8;
        memcpy(data,desired.p,6);memcpy(data+6,desired.p+7,2);
        if(len==10)put16(data+8,desired.w(10));
        return true;
      case 132:return full(223);
      case 133:return full(224);
      case 240:return full(239);
      case LedOptions:return full(0x3009);
      case PowerProfile:return goodPower(desired)&&full(0x300f);
      case 184:return full(185);
    }
    return false;
  }
};

struct Dirty {
  uint8_t key=0;
  char name[41]{};
  Block expected;
};

class Reader {
  enum class Step:uint8_t {
    Page,Version,Variant,Firmware,Boxes,Status,Identity,FinishUID,FinishStatus,
    ConfirmUID,ConfirmBoxes,ConfirmPre,Extra,Compare,Throttle,ConfirmLast,Set,Readback,
    AuditUID,AuditStatus,ModeReadback,ModeCompare,Metadata
  };
  struct Task{Step step;uint8_t key,selector;};
  Port& port;
  Task jobs[64]{};
  uint8_t count=0,at=0;
  bool connecting=false,hadError=false,started=false,sentSet=false,verifiedReboot=false;
  uint8_t retries=0,repeatBudget=0;
  bool pause=false;
  uint32_t pausedAt=0,lastPump=0;
  void quiet(uint32_t now){
    pause=true;pausedAt=now;io.cancel();
  }
  uint32_t txTime=0,checkTime=0,jobTime=0;
  Status protect;
  Block knownUid;
  Dirty pending[12];
  Change edit;
  Block echo,pendingModes;
  void add(Step s,int k,int selector=0){if(count<64)jobs[count++]={s,uint8_t(k),uint8_t(selector)};}
  void resetQueue(){
    if(started&&io.result==Wire::Busy)quiet(lastPump);
    io.cancel();at=count=0;started=connecting=sentSet=false;
    writing=saving=false;retries=0;repeatBudget=3;hadError=false;
  }
  void finish(const char* msg){
    message=msg;resetQueue();revision++;
  }
  void invalidate(){
    for(int i=0;i<256;i++)b[i].clear();
    status.valid=false;identified=usable=known=false;api=0;
    knownUid.clear();dirty=0;verifiedReboot=false;
  }
  int find(int k)const{
    for(int i=0;i<dirty;i++)if(pending[i].key==k&&
      (k!=CustomGet||!strcmp(pending[i].name,cliName)))return i;
    return -1;
  }
  void abort(const char* msg,bool forget=false){
    if(writing&&(sentSet||io.touched())){
      uncertain=true;
      msg="写入结果未知，请用 USB 核对";
      forget=true;
    }
    if(writing)status.valid=false;
    // A lost baseline may leave already verified RAM edits on the FC. Never
    // hide them behind an endless "save first" loop or assume they are gone.
    if(dirty&&(forget||!status.valid||status.armed)){
      uncertain=true;
      if(!forget)msg="未保存项需用 USB 核对";
    }
    if(forget)invalidate();
    finish(msg);
  }
  void lost(){
    bool unsaved=dirty>0;
    abort(unsaved?"链路中断，飞控有未保存项":"遥测已断开",true);
    if(unsaved)uncertain=true;
  }
  static int metaSlot(int page){return page?Info2+page-1:CustomInfo;}
  unsigned metaOffset(int pages=4)const{
    unsigned count=0;
    for(int i=0;i<pages;i++){
      auto& m=b[metaSlot(i)];if(m.n<3)break;
      count+=m.n-2;
    }
    return count;
  }
  bool beginTask(const Task& j,uint32_t now){
    txTime=now;
    if(j.step==Step::Metadata)return io.request(j.key,api,cliName,now,metaOffset(j.selector));
    if(j.step!=Step::Set){
      const char* name=cliName;
      if(saving&&j.key==CustomGet){
        if(j.selector>=dirty||pending[j.selector].key!=CustomGet)return false;
        name=pending[j.selector].name;
      }
      return io.request(j.key,api,name,now,metaQuery(j.key)?metaOffset():0);
    }
    if(!port.canWrite()||now-checkTime>35||!status.valid||status.armed||
       (status.reboot&&!(saving&&verifiedReboot))||uncertain||!protect.sameProfiles(status))return false;
    if(saving)return dirty&&io.start(250,nullptr,0,true,now);
    return edit.code&&io.start(edit.code,edit.data,edit.len,true,now);
  }
  bool checkStatus(const Block& z,bool modifying){
    Status fresh;
    if(!fresh.parse(api,z,b[119])){status.valid=false;abort("状态结构不匹配，已停止");return false;}
    if(fresh.armed){
      b[150].copy(z);status=fresh;
      abort("飞控已解锁，停止地面站请求");return false;
    }
    if((modifying&&!fresh.sameProfiles(protect))||
       (!connecting&&status.valid&&!fresh.sameProfiles(status))){
      if(dirty)uncertain=true;
      abort("配置组已变，请重新连接",true);return false;
    }
    b[150].copy(z);status=fresh;
    if(modifying&&fresh.reboot){
      // A smoothing change can flag reboot-required. Allow only the explicit
      // verified EEPROM save of that same session, never an extra RAM write.
      if(!saving&&sentSet&&edit.field.key==44&&edit.field.off>=25&&echo.same(edit.desired))
        verifiedReboot=true;
      else if(!saving||!verifiedReboot){abort("飞控需要重启，禁止写入");return false;}
    }
    return true;
  }
  void accept(const Task& j,uint32_t now){
    auto& z=io.out;
    const int k=j.key;
    switch(j.step){
      case Step::Version:
        b[1].copy(z);api=z.b(2);
        if(z.n!=3||z.b(1)!=1){abort("未知 MSP 版本");return;}
        break;
      case Step::Variant:
        b[2].copy(z);
        if(z.n!=4||memcmp(z.p,"BTFL",4)){abort("无法识别为 Betaflight");return;}
        break;
      case Step::Firmware:
        b[3].copy(z);identified=true;
        if(!supportedFirmware(b[1],z)){abort("仅识别版本，配置布局未验证");return;}
        break;
      case Step::Boxes:
        if(!z.n||z.b(0)!=0||z.n>152){abort("未能确认 ARM 标志");return;}
        b[119].copy(z);break;
      case Step::Status:case Step::FinishStatus:
        if(!checkStatus(z,false))return;
        break;
      case Step::Identity:
        if(validUid(z)){knownUid.copy(z);b[160].copy(z);known=true;}
        else {known=false;b[160].clear(Block::Broken);}
        usable=true;break;
      case Step::ConfirmUID:case Step::AuditUID:case Step::FinishUID:
        if(!knownUid.same(z)){
          if(dirty)uncertain=true;
          abort("飞控身份已变，请重新连接",true);return;
        }
        b[160].copy(z);break;
      case Step::Page:{
        bool good=goodRead(k,z);
        if(k==CustomGet||portSetting(k)||(k>=Cli1&&k<=CliLast)){
          const char* name=k==CustomGet?cliName:settingName(k);
          unsigned n=strlen(name);
          good=z.n>n+3&&!memcmp(z.p,name,n)&&!memcmp(z.p+n," = ",3);
          // Reject unprintable values, including embedded line breaks.
          for(unsigned j=n+3;good&&j<z.n;j++)if(z.p[j]<32||z.p[j]>126)good=false;
        }
        if(metaQuery(k)){
          const unsigned size=z.w(0);
          good=z.n>=3&&size>0&&size<=32768&&metaOffset()+z.n-2<=size&&
            (k==CustomInfo?(z.n>=6&&!memcmp(z.p+2,"pgn=",4)):
             (b[CustomInfo].n>=3&&size==unsigned(b[CustomInfo].w(0))));
          for(int i=2;good&&i<z.n;i++)if(z.p[i]!=10&&(z.p[i]<32||z.p[i]>126))good=false;
        }
        if(good)b[k].copy(z);
        else {b[k].clear(Block::Partial);hadError=true;}
        break;
      }
      case Step::Throttle:
        // BF's RC reply is in flight axes order even with a custom receiver map.
        // Do not infer throttle from a Mode 1/2 gimbal or the model's TX layout.
        if(z.n<8||z.n%2||z.w(6)<800||z.w(6)>1050){abort("飞控油门不在低位，禁止写入");return;}
        if(!saving&&edit.field.key==34&&edit.data[1]&&edit.data[2]>=auxCount(z)){
          abort("飞控通道数量已变化");return;
        }
        if(!saving&&edit.field.key==52&&edit.data[5]&&
           (edit.data[6]>=auxCount(z)||!auxInactive(z,edit.data[2],edit.data[3],edit.data[4]))){
          abort("请将调整开关拨出激活范围");return;
        }
        b[105].copy(z);break;
      case Step::ConfirmBoxes:
        if(!b[119].same(z)){abort("模式映射已变，请重新读取",true);return;}
        break;
      case Step::ConfirmPre:case Step::ConfirmLast:case Step::AuditStatus:
        if(!checkStatus(z,true))return;
        if(j.step==Step::ConfirmLast){
          if(now-txTime>85){abort("状态返回太慢，本次取消");return;}
          checkTime=now;
        }
        break;
      case Step::ModeCompare:
        if(!pendingModes.same(z)){uncertain=true;abort("模式逻辑已改变，暂停保存");return;}
        break;
      case Step::ModeReadback:
        if(!(saving?pendingModes:edit.modeExtra).same(z)){abort("模式逻辑回读不匹配");return;}
        if(!saving)edit.modeExtra.stamp=z.stamp;
        break;
      case Step::Metadata:
      case Step::Extra:
        if(!b[k].same(z)){abort("依赖项已变，本次取消");return;}
        break;
      case Step::Compare:{
        int index=saving?int(j.selector):find(k);
        if(saving&&(index>=dirty||pending[index].key!=k)){abort("保存清单已变");return;}
        // MSP_STATUS_EX contains live readings. Compare the profile identity
        // and dimensions instead of CPU load, cycle time or live mode flags.
        if(k==150){if(!checkStatus(z,true))return;break;}
        const auto& base=saving?pending[index].expected:edit.original;
        if(!base.same(z)){
          b[k].copy(z);if(index>=0)uncertain=true;
          abort("原值改变，已取消并更新");return;
        }
        break;
      }
      case Step::Set:
        sentSet=true;
        if(z.n&&(saving||edit.code!=0x3010||!edit.desired.same(z))){abort("意外的写响应");return;}
        break;
      case Step::Readback:{
        int index=saving?int(j.selector):find(k);
        if(saving&&(index>=dirty||pending[index].key!=k)){abort("缺少回读目标");return;}
        if(k==150){
          if(saving){if(!checkStatus(z,true))return;break;}
          Status actual,target=protect;
          if(edit.code!=210||!sentSet||!target.select(edit.field.off,edit.data[0]&63)||
             !actual.parse(api,z,b[119])||actual.armed||actual.reboot||!actual.sameProfiles(target)){
            abort("配置组未按预期切换");return;
          }
          protect=status=actual;b[150].copy(z);echo.copy(z);
          break;
        }
        auto& expected=saving?pending[index].expected:edit.desired;
        if(!expected.same(z)){abort("回读不匹配");return;}
        if(!saving)echo.copy(z);
        break;
      }
    }
    at++;started=false;retries=0;revision++;
    if(at==count){
      if(writing){
        if(saving){
          dirty=0;verifiedReboot=false;finish(status.reboot?"已保存并回读，请重启飞控":"飞控已响应保存，回读一致");
        }else{
          int key=edit.field.key;
          int i=find(key);if(i<0)i=dirty++;
          pending[i].key=key;pending[i].expected.copy(echo);
          if(key!=150)b[key].copy(echo);
          if(key==150){
            // Never offer a value from the previous PID, rate or battery group.
            // Only the fresh status, identity, version and box IDs survive.
            for(int slot=4;slot<256;slot++)
              if(slot!=119&&slot!=150&&slot!=160)b[slot].clear();
            spec.ready=false;
          }else if(key==CustomGet){
            strcpy(pending[i].name,cliName);
            // Invalidate aliases of the named setting in cached binary pages.
            // New pages always fetch their data again before offering an edit.
            for(int slot=4;slot<256;slot++){
              if(slot==CustomGet||metaQuery(slot)||portSetting(slot)||slot==119||
                 slot==150||slot==160||slot==105||slot==PortsV2)continue;
              b[slot].clear();
            }
            int slot=settingSlot(cliName);if(slot)b[slot].copy(echo);
          }else if(api>=49){
            b[CustomGet].clear();
            for(int s=Cli1;s<=CliLast;s++)b[s].clear();
          }
          if(key==34){pendingModes.copy(edit.modeExtra);b[238].copy(edit.modeExtra);}
          if(key==PortsV2)b[54].clear();
          if(key==Craft)b[10].clear();
          if(key==32)b[PowerProfile].clear();
          if(key==PowerProfile)b[32].clear();
          finish(status.reboot?"回读一致，请保存后重启":"回读一致，尚未保存到飞控");
        }
      }else finish(!known?"缺少唯一标识，仅可读取":hadError?"部分数据未提供":"已读取");
    }
  }
  void failed(const Task& j,Wire::Result r){
    if(r==Wire::Offline){lost();return;}
    if(r==Wire::Locked){abort("遥控器未满足写入条件");return;}
    if(r==Wire::Timeout||r==Wire::Broken){
      if(r==Wire::Timeout)timeouts++;else broken++;
      // Never repeat any part of a modifying transaction. Cancelled and
      // interrupted fragments must not leak into a different page.
      const bool retry=!writing&&!dirty&&!retries&&repeatBudget&&lastPump-jobTime<3900u;
      const bool touched=io.touched();
      if(!writing||!touched)quiet(lastPump);
      if(retry){
        ++retries;++retried;--repeatBudget;started=false;
        message="回传不完整，正在补读";revision++;return;
      }
    }else if(r==Wire::Refused)refused++;
    if(j.step==Step::Page||j.step==Step::Identity){
      b[j.key].clear(r==Wire::Timeout?Block::Expired:r==Wire::Broken?Block::Broken:Block::Refused);
      if(j.step==Step::Identity){known=false;usable=true;}
      hadError=true;
      // Optional requests may be missing on a specific target. Continue to
      // the next independent field. Identity/status checks still fail closed.
      at++;started=false;retries=0;revision++;
      if(at==count)finish("部分数据未提供");
      return;
    }
    if(j.step==Step::Status||j.step==Step::FinishStatus)status.valid=false;
    abort(r==Wire::Timeout?"读取超时，请检查遥测":r==Wire::Refused?"飞控拒绝了请求":"分包校验失败");
  }

  bool prepare(bool save,uint32_t now){
    if(!(save?canSave():writable())||!port.canWrite()||!port.online()||!status.valid||status.armed||
       uncertain||(save&&!dirty))return false;
    if(!save){
      int k=edit.field.key,i=find(k);
      if(k==150&&dirty)return false;
      if(k==34&&i>=0&&!pendingModes.same(b[238]))return false;
      if((k==PowerProfile&&(find(32)>=0||edit.original.b(0)!=status.power))||
         (k==32&&find(PowerProfile)>=0))return false;
      echo.clear();
      if(dirty&&((k==CustomGet)!=(pending[0].key==CustomGet)))return false;
      if(!edit.code||(!edit.original.same(b[k]))||(i<0&&dirty>=12)||
         (i>=0&&!edit.original.same(pending[i].expected)))return false;
    }
    resetQueue();protect=status;writing=true;saving=save;jobTime=now;
    add(Step::ConfirmUID,160);add(Step::ConfirmBoxes,119);add(Step::ConfirmPre,150);
    if(!save){
      if(edit.field.key==112&&edit.field.off%3==2)add(Step::Extra,94);
      if(edit.field.key==94&&edit.field.off>=39&&edit.field.off<=41)add(Step::Extra,112);
      if(edit.field.key==88){
        add(Step::Extra,Band1+edit.original.b(1)-1);
        if(edit.desired.b(1)!=edit.original.b(1))add(Step::Extra,Band1+edit.desired.b(1)-1);
        if(edit.field.off==3||edit.field.off==8){
          add(Step::Extra,Power1+edit.original.b(3)-1);
          if(edit.original.b(3)!=edit.desired.b(3))add(Step::Extra,Power1+edit.desired.b(3)-1);
        }
      }
      if(edit.field.key==34)add(Step::Extra,238);
      if(edit.field.key==52){add(Step::Extra,34);add(Step::Extra,238);}
      if(edit.field.key==CustomGet){
        for(int i=0;i<spec.pages;i++)add(Step::Metadata,metaSlot(i),i);
        const int slot=settingSlot(cliName);
        if(isBinding(slot)){
          add(Step::Extra,PortsV2);
          for(int k:uartBindings)if(k!=slot&&b[k].n)add(Step::Extra,k);
        }
        if(slot>=MspSpeedA&&slot<=MspSpeedC)add(Step::Extra,MspA+slot-MspSpeedA);
      }
      if(edit.field.key==84&&(edit.field.part<3||edit.field.part==7))add(Step::Extra,189);
      add(Step::Compare,edit.field.key);
    }else{
      if(find(34)>=0)add(Step::ModeCompare,238);
      for(int i=0;i<dirty;i++)add(Step::Compare,pending[i].key,i);
    }
    add(Step::Throttle,105);add(Step::ConfirmLast,150);add(Step::Set,0);
    if(!save)add(Step::Readback,edit.field.key);
    else for(int i=0;i<dirty;i++)add(Step::Readback,pending[i].key,i);
    if(saving?find(34)>=0:edit.field.key==34)add(Step::ModeReadback,238);
    add(Step::AuditUID,160);add(Step::AuditStatus,150);
    message="正在校验飞控与原值";revision++;return true;
  }
public:
  Wire io;
  Block b[256];
  Status status;
  const char* message="未连接飞控";
  char cliName[41]{};
  SettingSpec spec;
  uint32_t revision=0,timeouts=0,broken=0,refused=0,retried=0;
  int dirty=0,api=0;
  bool identified=false,usable=false,known=false,writing=false,saving=false,uncertain=false;
  explicit Reader(Port& p,Inbox& q):port(p),io(p,q){}
  bool busy()const{return at<count;}
  bool canQuery()const{return usable&&status.valid&&!status.armed&&port.online()&&port.groundAllowed();}
  bool writable()const{return canQuery()&&known&&!status.reboot&&!busy()&&!uncertain;}
  bool canSave()const{return dirty&&canQuery()&&known&&!busy()&&!uncertain&&(!status.reboot||verifiedReboot);}
  int key()const{return busy()?jobs[at].key:0;}
  int done()const{return at;}
  int total()const{return count;}
  int dirtyKey(int i)const{return i>=0&&i<dirty?pending[i].key:0;}
  bool pendingKey(int k)const{return find(k)>=0;}
  const char* pendingName(int i)const{
    return i>=0&&i<dirty&&pending[i].key==CustomGet?pending[i].name:"";
  }
  bool mixedEdit(int k)const{return dirty&&((k==CustomGet)!=(pending[0].key==CustomGet));}
  bool sent()const{return writing&&(sentSet||io.touched());}
  void clear(bool linkLoss=false){
    if(linkLoss)lost();
    else{
      if(dirty)uncertain=true;
      abort("未连接飞控",true);
    }
  }
  void acknowledge(){
    if(!busy()){invalidate();uncertain=false;finish("请重新连接飞控");}
  }
  void stop(){
    if(!busy())return;
    if(connecting&&!status.valid)usable=false;
    abort("请求已取消");
  }
  bool setCli(const char* name){
    if(!validKey(name)||busy())return false;
    spec.ready=false;
    if(name!=cliName)memcpy(cliName,name,strlen(name)+1);
    b[CustomGet].clear();
    for(int i=0;i<4;i++)b[metaSlot(i)].clear();
    return true;
  }
  // Only the foreground page may request data. New page supersedes uncompleted
  // reads. A write transaction owns the channel until verified or aborted.
  bool query(const uint8_t* keys,int n,uint32_t now,bool reconnect=false,bool keep=false){
    if(writing||n<0||n>48||(n&&!keys))return false;
    if(!port.online()){lost();return false;}
    if(!port.groundAllowed()){
      abort("遥控解锁信号未确认，已暂停");return false;
    }
    reconnect=reconnect||!usable||!status.valid||status.armed;
    if(reconnect&&dirty){
      if(!status.valid||status.armed)uncertain=true;
      message="有未保存项，请先核对";revision++;return false;
    }
    resetQueue();connecting=reconnect;jobTime=now;
    if(connecting){
      invalidate();
      add(Step::Version,1);add(Step::Variant,2);add(Step::Firmware,3);
      add(Step::Boxes,119);add(Step::Status,150);add(Step::Identity,160);
    }else{
      if(known)add(Step::FinishUID,160);
      add(Step::Status,150);
      if(!known)add(Step::Identity,160);
    }
    int depth=0;
    for(int i=0;i<n;i++){
      const int k=keys[i];
      if(k==1||k==2||k==3||k==119||k==150||k==160)continue;
      if(!readCode(k,49)||(k==CustomGet&&!validKey(cliName)))continue;
      if(!keep&&(k==CustomGet||!pendingKey(k)))b[k].clear();
      add(Step::Page,k);depth++;
      if(depth%6==0&&i+1<n)add(Step::Status,150);
    }
    if(depth)add(Step::FinishStatus,150);
    revision++;message=connecting?"正在识别飞控":"正在读取";return true;
  }
  template<unsigned N> bool query(const uint8_t (&keys)[N],uint32_t now){
    return query(keys,N,now,false);
  }
  bool apply(Param e,int v,uint32_t now){
    return !busy()&&edit.make(e,v,api,b)&&prepare(false,now);
  }
  bool applySetting(int v,uint32_t now){
    return !busy()&&edit.makeNamed(cliName,v,api,b,spec)&&prepare(false,now);
  }
  bool switchProfile(int kind,int target,uint32_t now){
    return !dirty&&!busy()&&edit.makeProfile(kind,target,api,b,status)&&prepare(false,now);
  }
  bool applyPair(const FilterPair& f,uint32_t now){
    return !busy()&&edit.makePair(f,api,b)&&prepare(false,now);
  }
  bool applyMode(const ModeRoute& r,uint32_t now){
    return !busy()&&edit.makeMode(r,api,b)&&prepare(false,now);
  }
  bool applyAdjustment(const AdjRoute& r,uint32_t now){
    return !busy()&&edit.makeAdjustment(r,api,b)&&prepare(false,now);
  }
  bool applyPort(const PortRoute& r,uint32_t now){
    return !busy()&&edit.makePort(r,api,b)&&prepare(false,now);
  }
  bool applyName(int key,const char* s,uint32_t now){
    return !busy()&&readCode(key,api)==0x3006&&edit.makeText(key,s,b)&&prepare(false,now);
  }
  bool save(uint32_t now){return prepare(true,now);}
  void pump(uint32_t now){
    lastPump=now;
    if(!port.online()){
      if(busy()||identified||usable||api||dirty)lost();
      return;
    }
    if(!busy())return;
    if(!port.groundAllowed()){abort("遥控解锁信号未确认，已暂停");return;}
    if(now-jobTime>4500u){abort("操作超时，已停止");return;}
    if(pause){
      if(now-pausedAt<30u)return;
      pause=false;
    }
    auto j=jobs[at];
    if(writing&&!port.canWrite()){abort("写入条件已变，已停止");return;}
    bool skipMeta=false;
    if(!started&&j.step==Step::Page&&metaQuery(j.key)){
      int prev=j.key==Info2?CustomInfo:j.key-1;
      skipMeta=!b[CustomGet].n||(j.key!=CustomInfo&&(!b[prev].n||metaOffset()>=unsigned(b[CustomInfo].w(0))));
    }
    if(!started&&j.step==Step::Page&&
       (skipMeta||(!readCode(j.key,api))||
        (j.key==134&&b[139].n>=14&&b[139].n==1+13*b[139].b(0))||
        (j.key==54&&b[PortsV2].n>1&&b[PortsV2].n==1+9*b[PortsV2].b(0)))){
      // Do not request a redundant legacy format or known-absent APIs.
      at++;if(at==count)finish(hadError?"部分数据未提供":"已读取");return;
    }
    if(!started&&j.step==Step::Page&&j.key>=Band1&&j.key<=Power8&&b[88].n==15){
      int idx=j.key>=Power1?j.key-Power1:j.key-Band1;
      if(!b[88].b(11)||idx>=b[88].b(j.key>=Power1?14:12)){at++;if(at==count)finish("已读取");return;}
    }
    if(!started){
      if(!beginTask(j,now)){
        if(j.step==Step::Set)abort("状态过期，已取消");
        else failed(j,Wire::Refused);
        return;
      }
      started=true;
    }
    if(j.step==Step::Set&&io.transmitting()&&now-checkTime>(sentSet?95u:35u)){abort("写入窗口过期");return;}
    auto r=io.tick(now);
    if(j.step==Step::Set&&io.touched())sentSet=true;
    if(r==Wire::Busy)return;
    if(r==Wire::Ready)accept(j,now);
    else failed(j,r);
  }
  void tick(uint32_t now){
    // If this iteration only consumed a reply, the next query may use the
    // transmitter. Never offer more than one outbound fragment per tick.
    bool canAdvance=started&&io.result==Wire::Busy&&!io.transmitting()&&!writing;
    pump(now);
    if(canAdvance&&busy()&&!started&&!writing)pump(now);
  }
};
} // namespace loz
