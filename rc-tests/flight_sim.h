// SPDX-License-Identifier: GPL-2.0-or-later
// Deterministic synthetic controller. Compiled into tests and the desktop build ONLY.
#pragma once
#include "../mk3src/radio/src/gui/colorlcd/loz/loz_msp.h"
#include "../mk3src/radio/src/gui/colorlcd/loz/loz_link.h"
#include <algorithm>
#include <vector>
#include <map>
#include <string>
#include <cmath>
#include <cstdlib>
#include <cassert>

namespace loz {
namespace test {
using Data=std::vector<uint8_t>;
inline void w(Data& a,int i,int v){a.at(i)=v;a.at(i+1)=v>>8;}
inline void d(Data& a,int i,uint32_t v){w(a,i,v);w(a,i+2,v>>16);}
inline void append(Data& a,const std::string& s){a.insert(a.end(),s.begin(),s.end());}
inline void pstr(Data& a,const std::string& s){a.push_back(uint8_t(s.size()));append(a,s);}
inline uint8_t check(const uint8_t* a,int n){
  uint8_t crc=0;
  for(int i=0;i<n;i++){
    crc^=a[i];
    for(int j=0;j<8;j++)crc=uint8_t((crc<<1)^((crc&0x80)?0xd5:0));
  }
  return crc;
}

struct FC {
  int api=0,cycle=0,pid=0,rate=1,power=0,uid=0x23;
  int lastCode=0,readCount=0,writeCount=0,eeprom=0;
  uint8_t tx=0;
  bool armed=false,reboot=false,silent=false,armedOnApply=false,reject=false;
  bool shortStatus=false,noUid=false,noAck=false,ignore=false,invalidBoxes=false;
  int drop=0,breakSeq=0,profileChangeAt=0,uidChangeAt=0;
  std::map<std::string,std::string> settings;
  std::map<std::string,std::string> descriptions;
  bool badEcho=false;
  bool auxMove=false;
  int pidCount=4,rateCount=4,cellCount=3;
  std::map<int,Data> groups[3][12];
  Data state[256];
  Data frame;
  std::vector<unsigned> trace;
  int command=0,total=0,seq=0;
  FC(int v=49){reset(v);}
  void reset(int v){
    for(auto& s:state)s.clear();
    trace.clear();frame.clear();command=total=cycle=pid=power=writeCount=readCount=eeprom=0;
    rate=1;uid=0x23;pidCount=4;rateCount=4;cellCount=3;
    for(auto& kind:groups)for(auto& member:kind)member.clear();
    armed=v==99;silent=v==98;api=(v==99||v==98?49:v);
    settings.clear();descriptions.clear();
    static const char* const values[]={"DSHOT600","PT1","250","3","3","PT1","OFF","100","CRSF","MSP","DROP","1"};
    for(int i=0;i<12;i++)settings[settingName(Cli1+i)]=values[i];
    static const char* const ports[]={"UART2","UART3","UART1","UART1","NONE",
      "VCP","NONE","NONE","UART4","NONE","NONE","MAVLINK","NONE","NONE",
      "57600","AUTO","AUTO","115200","115200","115200","115200"};
    for(int i=RxPort;i<=MspSpeedC;i++)settings[settingName(i)]=ports[i-RxPort];
    for(int k:uartBindings)if(k<RxPort||k>MspSpeedC)settings[settingName(k)]="NONE";
    settings[settingName(TextSpeed)]="115200";
    settings["rssi_offset"]="-5";
    settings["telemetry_disabled_voltage"]="OFF";
    settings["gyro_lpf1_type"]="PT1";
    settings["rc_smoothing"]="ON";
    settings["osd_rssi_alarm"]="20";
    auto& a=state;
    a[1]={0,1,uint8_t(api)};
    append(a[2],"BTFL");
    a[3]={uint8_t(api<47?4:api==47?25:26),uint8_t(api<47?api-41:api==48?6:12),uint8_t(api==45?3:api==47?5:2)};
    if(api>=47)pstr(a[3],api==47?"2025.12.5":api==48?"2026.6.2":"2026.12.2");
    append(a[4],"H743");a[4].insert(a[4].end(),{0,0,2,9});
    pstr(a[4],"STM32H743");pstr(a[4],"H743 DEMO");pstr(a[4],"TEST");
    a[4].resize(a[4].size()+32,0);a[4].insert(a[4].end(),{255,2,64,31,0,0,0,0,5,1});
    append(a[5],"Dec 10 202612:20:01d3e12f3");
    append(a[10],"FLOW 5");
    a[119]={0,1,2,13,15,19,27,28,29,30,8,6,35,36,46,40,41,42,43,39,45};
    append(a[116],"ARM;ANGLE;HORIZON;BEEPER;LEDLOW;OSD DISABLE;FAILSAFE;AIR MODE;3D;FPV ANGLE MIX;CAMSTAB;HEADFREE;FLIP OVER AFTER CRASH;PREARM;GPS RESCUE;USER1;USER2;USER3;USER4;VTX PIT MODE;PARALYZE;");
    a[32]={33,43,35,0,0,1,1,0,0,0,0,0,0};
    w(a[32],3,1400);w(a[32],7,330);w(a[32],9,430);w(a[32],11,350);
    a[34]={0,0,32,48,1,1,0,16,13,2,32,48,35,3,32,48,19,4,0,16};
    a[34].resize(80);a[238]={20};
    for(int i=0;i<20;i++)a[238].insert(a[238].end(),{a[34][i*4],0,0});
    a[36].resize(4);d(a[36],0,(1ul<<3)|(1ul<<7)|(1ul<<16)|(1ul<<18)|(1ul<<22));
    a[38].resize(6);a[40]={1,6,10,1,168,1,0,0};a[42]={3,0};
    a[44].resize(api>=47?39:38);a[44][0]=9;
    w(a[44],1,1900);w(a[44],3,1500);w(a[44],5,1050);w(a[44],8,885);w(a[44],10,2115);
    w(a[44],14,1350);a[44][22]=25;a[44][27]=api>=47?30:0;a[44][30]=30;a[44][31]=1;
    for(int j=32;j<=37;j++)a[44][j]=uint8_t(j+7);
    if(api>=47)a[44][38]=7;
    a[46].resize(64);
    for(int i=0;i<16;i++){w(a[46],i*4,i*21);a[46][i*4+2]=15;a[46][i*4+3]=255;}
    a[48].resize(130);a[48][128]=1;
    for(int i=0;i<12;i++)d(a[48],i*4,((i+2)<<4)|((i%2)?5:10)|(uint32_t(i+1)<<(api<46?18:22)));
    a[50]={0};a[52]={0,5,16,32,1,6};a[52].resize((api>=48?10:6)*12);
    a[PortsV2]={5};
    for(int i=0;i<5;i++){
      Data port={uint8_t(i?(api>=47?50+i:i-1):20),0,0,0,0,5,5,0,5};
      const int masks[]={1,1,64,2,2048};d(port,1,api>=49?0:masks[i]);
      a[PortsV2].insert(a[PortsV2].end(),port.begin(),port.end());
      a[54].insert(a[54].end(),port.begin(),port.begin()+3);
      a[54].insert(a[54].end(),port.begin()+5,port.end());
    }
    a[56]={1,5,10,0,110,10,1};a[61]={5,0,25};if(api>=47)a[61].push_back(0);
    a[64]={0,1,3,2,4,5,6,7};a[75]={15,10,232,3,0,100,0,1};
    for(int i=0;i<16;i++)a[77].insert(a[77].end(),{uint8_t(i<4?0:1),220,5});
    int osds=api==45?77:api==46?80:api==47?86:api==48?98:99;
    a[84]={65,3,0,20,176,4,0,uint8_t(osds),100,0};
    a[84].resize(10+2*osds);
    int on[]={1,2,6,7,8,11,12,14,15,21,22,46,55};
    for(int i=0;i<13;i++){
      int x=i%2?42:2,y=i/2*2+1;
      if(i==1){x=26;y=10;}
      w(a[84],10+2*on[i],0x800|((x&32)<<5)|(x&31)|(y<<5));
    }
    a[84].push_back(api==45?26:31);
    for(int i=0;i<(api==45?26:31);i++)a[84].push_back(i<8);
    a[84].insert(a[84].end(),{2,0,0,1,0,255,255,20,255,255,0,0,3,1,2,24,11});
    if(api>=46)a[84].insert(a[84].end(),{60,0});
    if(api>=47)a[84].insert(a[84].end(),{161,255});
    a[88]={3,5,1,1,0,0,0,1,1,0,0,1,5,8,3};w(a[88],5,5658);
    a[90]={1,2,0,7,0,0,38,2,0,0,0,0,48,125,0,0,0,0,0,80};
    a[92].resize(api>=48?56:49);
    a[92][0]=250;w(a[92],1,75);w(a[92],3,100);w(a[92],20,250);w(a[92],22,500);w(a[92],26,150);
    w(a[92],29,250);w(a[92],31,500);w(a[92],33,75);w(a[92],35,150);
    w(a[92],39,300);w(a[92],41,100);w(a[92],45,600);a[92][43]=3;a[92][44]=100;a[92][47]=5;a[92][48]=3;
    if(api>=48){w(a[92],49,50);w(a[92],51,500);a[92][53]=a[92][54]=a[92][55]=100;}
    a[94].resize(61);a[94][17]=60;w(a[94],21,80);a[94][27]=1;a[94][30]=5;a[94][31]=20;
    w(a[94],32,120);w(a[94],34,125);w(a[94],36,120);
    a[94][39]=api>=47?40:30;a[94][40]=api>=47?46:34;
    a[94][42]=37;a[94][43]=20;a[94][46]=15;a[94][47]=100;
    a[94][50]=2;a[94][51]=25;a[94][52]=15;a[94][53]=90;a[94][54]=7;
    a[94][57]=0;a[94][58]=65;w(a[94],59,1350);
    a[96].resize(api==45?3:api==46?4:api==49?6:5);
    a[102].resize(18);a[103].resize(16);a[104].resize(16);a[105].resize(32);
    for(int i=0;i<16;i++){
      if(i<8)w(a[103],i*2,1500);
      if(i<4)w(a[104],i*2,1000);
      w(a[105],i*2,i==3?988:i<3?1500:(i%3)*500+1000);
    }
    a[106].resize(api>=49?23:18);a[106][0]=1;a[106][1]=19;d(a[106],2,311234567);d(a[106],6,1211234567);
    w(a[106],10,118);w(a[106],12,32);w(a[106],14,1173);w(a[106],16,115);
    if(api>=49){w(a[106],18,82);w(a[106],20,120);a[106][22]=23;}
    a[107]={3,0,108,0,1};a[108].resize(6);a[109]={50,0,0,0,0,0};a[110]={242,84,0,240,3,104,0,122,9};
    a[111]={7,10,67,67,62,0,50,0,0,0,10,7,7,10,0,100,0,0,0,0,0,0,3};
    w(a[111],16,1998);w(a[111],18,1998);w(a[111],20,1998);
    if(api>=47)a[111].push_back(50);
    a[112]={45,80,40,47,84,46,45,80,0,50,75,75,40,0,0};
    if(api>=47){a[112][2]=30;a[112][5]=34;}
    append(a[117],"ROLL;PITCH;YAW;LEVEL;MAG;");
    a[120].resize(8*12);
    for(int i=0;i<8;i++){int j=i*12;w(a[120],j,1000);w(a[120],j+2,2000);w(a[120],j+4,1500);a[120][j+6]=100;a[120][j+7]=255;}
    a[124]={0,0,0,0,0,0};a[125]={0,0,0,50,0};a[126]={2,2,1,1,1,0,0};if(api>=47)a[126].resize(11);
    for(int k=0;k<18;k++)a[127].insert(a[127].end(),{uint8_t(k/6),uint8_t(k%6),uint8_t(k%16)});
    a[128]={10,242};a[129]={10,84,0,6,4};
    a[130]={6,120,5,242,84,0,104,0,0,122,9};a[131]={0,0,208,7,232,3,4,14,1,0};
    if(api>=49){a[131].push_back(60);a[131].push_back(7);}
    a[132]={1,0,1,1,0,1};a[133]={0,0};a[135].resize(api>=46?26:24);
    int res[]={45,30,20,750,1100,1700,1300};
    for(int i=0;i<7;i++)w(a[135],2*i,res[i]);
    a[135][14]=1;a[135][15]=8;w(a[135],16,750);w(a[135],18,150);w(a[135],22,15);
    if(api>=46)w(a[135],24,10);
    a[136]={15,10,0,0,20,0,20,0,20,0,30,0,0,0};
    a[139].resize(1+4*13);a[139][0]=4;
    a[140].resize(53);a[145]={1,1,1};
    a[180]={3};a[184]={0,0,0,0,2,0,0,0,0};a[189]={53,20};
    a[Reorder]={4,0,1,2,3};a[VtxLive]={3};a[OsdWarning]={1,0};
    a[LedOptions]={90,12,0,30,0};a[ActiveSensors]={8,7,2,1,0,0,0};a[ActiveGyro]={1,8};
    a[Mcu].push_back(255);pstr(a[Mcu],"STM32H743");a[PowerProfile]={0,74,1,174,1,94,1,164,1,120,5,0,20};
    int i=0;
    for(auto s:{"LZ PILOT","FLOW 5","FREESTYL","PARK","DEMO","6S 1400"}){
      a[Pilot+i].push_back(i==4?6:i==5?11:i+1);pstr(a[Pilot+i++],s);
    }
    for(int j=Msg0;j<=Msg3;j++){a[j].push_back(j-Msg0+7);pstr(a[j],"");}
    const int freqs[5][8]={{5865,5845,5825,5805,5785,5765,5745,5725},{5733,5752,5771,5790,5809,5828,5847,5866},{5705,5685,5665,5645,5885,5905,5925,5945},{5740,5760,5780,5800,5820,5840,5860,5880},{5658,5695,5732,5769,5806,5843,5880,5917}};
    for(i=0;i<5;i++){
      Data& h=a[Band1+i];h.push_back(i+1);pstr(h,i==4?"RACEBAND ":"BAND     ");
      h.push_back("ABEFR"[i]);h.push_back(1);h.push_back(8);
      for(int f:freqs[i]){h.push_back(f);h.push_back(f>>8);}
    }
    for(i=0;i<3;i++){
      Data& h=a[Power1+i];h.push_back(i+1);h.push_back(i);h.push_back(0);
      pstr(h,i==0?"25":i==1?"100":"200");
    }
    a[240]={0,0,0,0};a[242].resize(16*7);a[254].resize(8);
    // Separate simulator records for each bank. No physical profiles are read.
    for(int kind=0;kind<3;kind++)for(int j=0;j<12;j++){
      auto& slots=groups[kind][j];
      int title=kind==0?PidTitle:kind==1?RateTitle:PowerTitle;
      slots[title]=a[title];
      if(j!=(kind==1?rate:0)){
        slots[title].resize(1);
        pstr(slots[title],(kind==0?"PID ":kind==1?"RATE ":"BAT ")+std::to_string(j+1));
      }
      if(!kind){
        for(int k:{92,94,112,140})slots[k]=a[k];
        slots[112][0]=uint8_t(45+j);
      }else if(kind==1){
        slots[111]=a[111];slots[111][0]=uint8_t(6+j);
      }else{
        slots[32]=a[32];slots[PowerProfile]=a[PowerProfile];slots[PowerProfile][0]=uint8_t(j);
      }
    }
  }

  bool apply(int cmd,const Data& data){
    if(armed||reject)return false;
    writeCount++;
    if(ignore)return true;
    int key=cmd==202?112:cmd==204?111:cmd==218?125:cmd==33?32:
      cmd==37?36:cmd==47?46:cmd==51?50:cmd==93?92:cmd==95?94:cmd==185?184:
      cmd==223?132:cmd==224?133:cmd==239?240:cmd==0x300f?PowerProfile:cmd==0x3009?LedOptions:0;
    if(key){
      if(data.size()!=state[key].size())return false;
      state[key]=data;
    }else if(cmd==41||cmd==57){
      auto& b=state[cmd==41?40:56];int i=1;
      for(;i<int(b.size())&&b[i+1]!=data[0];i+=b[i]+1){}
      if(i>=int(b.size())||int(data.size())!=b[i]-1)return false;
      memcpy(&b[i+3],data.data()+1,data.size()-1);
    }else if(cmd==45){
      if(data.size()!=23&&data.size()!=29&&data.size()!=31&&data.size()!=32)return false;
      if(memcmp(data.data(),state[44].data(),22))return false;
      if(data.size()>23)reboot=true;
      memcpy(state[44].data(),data.data(),data.size());
    }else if(cmd==212){
      if(data.size()!=13||int(state[120].size())<12*(data[0]+1))return false;
      memcpy(&state[120][12*data[0]],data.data()+1,12);
    }else if(cmd==221){
      if(data.size()!=3||data[2]>=16)return false;
      auto& b=state[127];
      for(unsigned i=0;i+2<b.size();i+=3)if(b[i]==data[0]&&b[i+1]==data[1]){b[i+2]=data[2];return true;}
      return false;
    }else if(cmd==222){
      if(data.size()!=8&&!(api==49&&data.size()==10))return false;
      auto& b=state[131];
      memcpy(&b[0],data.data(),6);b[7]=data[6];b[8]=data[7];
      if(data.size()==10)memcpy(&b[10],&data[8],2);
    }else if(cmd==210){
      if(data.size()!=1)return false;
      int code=data[0],kind=code&64?2:code&128?1:0,dest=code&63;
      if((code&192)==192||(kind==2&&api<48)||dest>=12||dest>=(kind==0?pidCount:kind==1?rateCount:cellCount))return false;
      int& active=kind==0?pid:kind==1?rate:power;
      if(active<0||active>=12)return false;
      for(auto& entry:groups[kind][active])entry.second=state[entry.first];
      active=dest;
      for(auto& entry:groups[kind][active])state[entry.first]=entry.second;
    }else if(cmd==250){
      if(!data.empty())return false;
      eeprom++;
    }else if(cmd==0x3010&&api==49){
      std::string line(data.begin(),data.end());auto sep=line.find(" = ");
      if(sep==std::string::npos||line.find(" = ",sep+1)!=std::string::npos)return false;
      auto name=line.substr(0,sep),val=line.substr(sep+3);
      if(name=="p_roll"){
        if(atoi(val.c_str())<0||atoi(val.c_str())>250)return false;
        state[112][0]=uint8_t(atoi(val.c_str()));
      }else{
        if(!settings.count(name))return false;
        settings[name]=val;
      }
    }else if(cmd==0x3007){
      if(data.size()<2||data[1]+2!=int(data.size()))return false;
      if(data[0]>=1&&data[0]<=4)state[Pilot+data[0]-1]=data;
      else if(api>=47&&data[0]>=7&&data[0]<=10)state[Msg0+data[0]-7]=data;
      else if(api>=48&&data[0]==11)state[PowerTitle]=data;
      else return false;
    }else if(cmd==89){
      if((data.size()!=2&&data.size()!=4&&data.size()!=5)||data[0]>63||data[1])return false;
      if(data.size()>=4){
        if(data[2]<1||data[2]>state[88][14]||data[3]!=state[88][4])return false;
        state[88][3]=data[2];
      }
      if(data.size()==5)state[88][8]=data[4];
      int b=data[0]/8+1,c=data[0]%8+1;
      auto& h=state[Band1+b-1];
      if(h.size()<30)return false;
      state[88][1]=b;state[88][2]=c;
      w(state[88],5,u16(h.data()+h[1]+5+2*(c-1)));
    }else if(cmd==85){
      auto& b=state[84];
      if(data.size()>=10&&data[0]==255){
        if(data[1]!=b[1]||data[6]||data[7])return false;
        memcpy(&b[2],&data[2],4);b[8]=data[8];b[9]=data[9];
        if(data.size()>10){
          unsigned t=10+2*b[7];t+=1+b[t];t+=1+2*b[t];
          if(data.size()<16||data.size()-16>b.size()-(t+8))return false;
          memcpy(&b[t],&data[10],2);memcpy(&b[t+3],&data[12],4);
          if(data.size()>16)memcpy(&b[t+8],&data[16],data.size()-16);
        }
      }else if(data.size()!=4)return false;
      else if(data[0]==254){
        unsigned t=10+2*b[7];t+=b[t]+1;
        if(data[1]>=b[t])return false;
        b[t+1+data[1]*2]=data[2];b[t+2+data[1]*2]=data[3];
      }else if(data[3]==1&&data[0]<b[7]){
        b[10+data[0]*2]=data[1];b[11+data[0]*2]=data[2];
      }else if(!data[3]&&data[0]<b[10+2*b[7]])b[11+2*b[7]+data[0]]=data[1];
      else return false;
    }else if(cmd==35){
      if(data.size()!=7||data[0]>=state[238][0]||data[2]>=14||data[3]>48||data[4]>48||
         data[5]>1||data[6]!=0)return false;
      memcpy(&state[34][4*data[0]],&data[1],4);
      auto x=&state[238][1+3*data[0]];x[0]=data[1];x[1]=data[5];x[2]=data[6];
    }else if(cmd==0x100a){
      if(api>=49||data.empty()||!data[0]||int(data.size())!=1+data[0]*9)return false;
      auto& ports=state[PortsV2];
      for(int i=1;i<int(data.size());i+=9){
        int j=1;while(j<int(ports.size())&&ports[j]!=data[i])j+=9;
        if(j>=int(ports.size()))return false;
        memcpy(ports.data()+j+1,data.data()+i+1,8);
      }
    }else if(cmd==49||cmd==53){
      int stride=cmd==53?(api>=48?10:6):4;
      auto& b=state[cmd==53?52:48];
      if(int(data.size())!=stride+1||(data[0]+1)*stride>int(b.size()))return false;
      memcpy(b.data()+data[0]*stride,data.data()+1,stride);
    }else return false;
    return true;
  }
  Data read(int cmd,const Data& data){
    readCount++;
    if(profileChangeAt==readCount)pid++;
    if(uidChangeAt==readCount)uid++;
    if(cmd==150){
      Data b(api==45?22:api==46?24:api==47?25:27);
      w(b,0,250);w(b,4,43);b[6]=uint8_t((armed?1:0)|128);
      b[10]=pid;w(b,11,22);b[13]=uint8_t(pidCount);b[14]=rate;b[15]=0;
      b[16]=api<47?26:api==47?29:30;b[21]=reboot;
      if(api>=46)w(b,22,46);
      if(api>=47)b[24]=uint8_t(rateCount);
      if(api>=48){b[25]=uint8_t(cellCount);b[26]=power;}
      if(shortStatus)b.resize(12);
      return b;
    }
    if(cmd==105&&auxMove){auxMove=false;w(state[105],14,2000);}
    if(cmd==119&&invalidBoxes)return Data{13,1,0};
    if(cmd==160)return noUid?Data(12):Data{uint8_t(uid),0xcd,0x50,0x19,15,255,82,65,54,49,75,18};
    if(cmd==108){
      w(state[108],0,52);w(state[108],2,-23);w(state[108],4,117);
    }
    if(cmd==102){
      cycle++;
      for(int i=0;i<9;i++)w(state[102],2*i,int(11*std::sin(.31*cycle+i))+(i==2?512:0));
    }
    if(cmd==0x1009)return state[PortsV2];
    if(cmd==0x3006&&data.size()==1){
      int i=data[0];if(i==11)return state[PowerTitle];if(i==6)return state[Release];
      if(i>=1&&i<=4)return state[Pilot+i-1];
      if(i>=7&&i<=10&&api>=47)return state[Msg0+i-7];
    }
    if(cmd==0x3011&&api>=49&&data.size()>=4){
      std::string name(data.begin(),data.end()-3);
      if(data[data.size()-3]||!validKey(name.c_str()))return {};
      unsigned offset=u16(&data[data.size()-2]);
      std::string info="pgn=34\ntype=uint8\nmin=0\nmax=250\ndefault=45";
      if(name=="motor_pwm_protocol")
        info="pgn=4\ntype=lookup\nvalues=PWM,ONESHOT125,ONESHOT42,MULTISHOT,BRUSHED,DSHOT150,DSHOT300,DSHOT600,PROSHOT1000,DISABLED\ndefault=DSHOT600";
      int key=settingSlot(name.c_str());
      if(isBinding(key)||name=="rx_uart")info="pgn=3\ntype=lookup\nvalues=NONE,VCP,UART1,UART2,UART3,UART4,UART5\ndefault=NONE";
      else if(key>=ProtoA&&key<=ProtoC)info="pgn=3\ntype=lookup\nvalues=NONE,MAVLINK,FRSKY_HUB,HOTT,LTM,SMARTPORT\ndefault=NONE";
      else if(key)info="pgn=3\ntype=lookup\nvalues=AUTO,9600,19200,38400,57600,115200,230400,250000,400000,460800,500000,921600\ndefault=AUTO";
      if(name=="rssi_offset")info="pgn=7\ntype=int8\nmin=-100\nmax=100\ndefault=0";
      if(name=="gyro_lpf1_type"||name=="dterm_lpf1_type")info="pgn=4\ntype=lookup\nvalues=PT1,BIQUAD,PT2,PT3\ndefault=PT1";
      if(name=="telemetry_disabled_voltage")info="pgn=6\ntype=bitset\nvalues=OFF,ON\ndefault=OFF";
      if(name=="rc_smoothing")info="pgn=6\ntype=lookup\nvalues=OFF,ON\ndefault=ON";
      if(name=="osd_rssi_alarm")info="pgn=6\ntype=uint8\nmin=0\nmax=100\ndefault=20";
      if(name=="gyro_lpf1_static_hz")info="pgn=3\ntype=uint16\nmin=0\nmax=1000\ndefault=250";
      if(descriptions.count(name))info=descriptions[name];
      if(offset>=info.size())return {};
      Data result={uint8_t(info.size()),uint8_t(info.size()>>8)};
      append(result,info.substr(offset,45));return result;
    }
    if(cmd==0x3010&&api>=49){
      std::string name(data.begin(),data.end());
      if(settings.count(name)){Data b;append(b,name+" = "+settings[name]);return b;}
      if(name=="p_roll"){
        Data b;append(b,name+" = "+std::to_string(state[112][0]));return b;
      }
      return {};
    }
    int k=cmd==0x3001?Reorder:cmd==0x3004?VtxLive:cmd==0x3005?OsdWarning:
      cmd==0x3008?LedOptions:cmd==0x300a?ActiveSensors:cmd==0x300c?Mcu:
      cmd==0x300d?ActiveGyro:cmd==0x300e?PowerProfile:cmd;
    if((cmd==137||cmd==138)&&data.size()==1&&data[0]>=1&&data[0]<=8)
      k=(cmd==137?Band1:Power1)+data[0]-1;
    return k>0&&k<256?state[k]:Data{};
  }
  void reply(Inbox& box,int cmd,const Data& bytes,bool error=false,int chunk=58){
    const bool v2=cmd>254;
    unsigned i=0,j=0;
    do{
      Data p={0xea,0,0x7b,0xea,0xc8,uint8_t((v2?0x40:0x20)|(tx++&15)|(j?0:16)|(error?128:0))};
      if(j&&breakSeq==cmd)p[5]^=1;
      if(!j){
        if(v2){
          p.push_back(0);p.push_back(cmd);p.push_back(cmd>>8);
          p.push_back(bytes.size());p.push_back(bytes.size()>>8);
        }else{
          p.push_back(bytes.size()>=255?255:int(bytes.size()));p.push_back(cmd);
          if(bytes.size()>=255){p.push_back(bytes.size());p.push_back(bytes.size()>>8);}
        }
      }
      while(i<bytes.size()&&int(p.size())<chunk+5)p.push_back(bytes[i++]);
      p[1]=uint8_t(p.size()-1);p.push_back(check(p.data()+2,p.size()-2));
      box.accept(p.data(),int(p.size()));j++;
    }while(i<bytes.size());
  }
  bool send(const uint8_t* p,int n,bool write,Inbox& box){
    if(n<2||n>8)return false;
    bool v2=(p[0]&96)==64;
    if(!v2&&(p[0]&96)!=32)return false;
    if(p[0]&16){
      if(n<(v2?6:3))return false;
      frame.clear();command=v2?p[2]+256*p[3]:p[2];total=v2?p[4]+256*p[5]:p[1];
    }else if((p[0]&15)!=seq)return false;
    seq=(p[0]+1)&15;
    frame.insert(frame.end(),p+1,p+n);
    int h=v2?5:2;
    if(int(frame.size())<h+total)return true;
    int cmd=lastCode=command;
    trace.push_back(cmd);
    if(trace.size()>512)trace.erase(trace.begin(),trace.begin()+256);
    if(silent||cmd==drop)return true;
    Data arg(frame.begin()+h,frame.begin()+h+total);
    if(write){
      if(armedOnApply)armed=true;
      bool good=apply(cmd,arg);
      if(!noAck){
        Data echo;if(good&&cmd==0x3010){echo=arg;if(badEcho)echo.back()^=1;}
        reply(box,cmd,echo,!good);
      }
    }else{
      auto answer=read(cmd,arg);
      reply(box,cmd,answer,answer.empty());
    }
    return true;
  }
};
} // test
} // loz
