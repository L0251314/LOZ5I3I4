// SPDX-License-Identifier: GPL-2.0-or-later
// Versioned layouts with asymmetric getter and setter payloads.
inline int meterRow(const Block& b,int k,int o){
  int size=k==56?5:6,found=-1;
  if(!b.n||b.b(0)>12||b.n!=1+b.b(0)*(size+1))return -1;
  for(int i=2;i<b.n;i+=size+1){
    if(b.b(i-1)!=size||!b.has(i,size))return -1;
    for(int j=2;j<i;j+=size+1)if(b.b(i)==b.b(j))return -1;
    if(o>=i+2&&o<i+size)found=i;
  }
  return found;
}
inline bool goodPower(const Block& a){
  return a.n==13&&a.w(1)>=100&&a.w(3)<=500&&a.w(1)<=a.w(5)&&
    a.w(5)<=a.w(7)&&a.w(7)<=a.w(3)&&a.b(11)<=24&&a.b(12)<=100;
}
inline bool receiverShape(int api,const Block& a){
  // The last six bytes (+ model ID from 1.47) are private binding data.
  return a.n==(api>=47?39:38)&&a.b(0)==9&&a.b(7)==0&&
    a.w(5)>=750&&a.w(5)<a.w(3)&&a.w(3)>=1200&&a.w(3)<=1700&&
    a.w(3)<a.w(1)&&a.w(1)<=2250&&a.w(8)>=750&&a.w(10)<=2250&&a.w(8)<a.w(10)&&
    a.w(14)>=1000&&a.w(14)<=2000&&a.w(14)%10==0&&a.b(22)<=90&&
    a.b(30)<=250&&a.b(31)<=1;
}
inline bool beeperBit(int t){
  return (t>=3&&t<=5)||(t>=8&&t<=17)||(t>=19&&t<=22);
}
inline bool featureBit(int bit,int api){
  return bit==5||bit==7||bit==9||bit==16||bit==17||bit==18||
         bit==22||bit==27||bit==28||(bit==8&&api>=47);
}
inline Limits extLimits(Param e,int api,const Block& a){
  int o=e.off;
  switch(e.key){
    case 40:case 56:{
      int i=meterRow(a,e.key,o);if(i<0)break;
      if(e.key==56){
        if(a.b(i+1)||!a.b(i+3)||!a.b(i+4))break;
        if(a.b(i)==10||a.b(i)==20||a.b(i)==30||a.b(i)==40)return {1,255};
        break;
      }
      bool adc=a.b(i)==10&&a.b(i+1)==1,virt=a.b(i)==80&&a.b(i+1)==0;
      if(!adc&&!virt)break;
      if(o==i+2){
        if(a.s(o)<0)return {-16000,-1,2};
        return {1,16000,2};
      }
      if(o==i+4)return adc?Limits(-32000,32000,2):Limits(0,16000,2);
      break;
    }
    case 44:
      if(!receiverShape(api,a))break;
      if(o==22)return {0,90};
      if(!a.b(31)&&!a.b(25)&&!a.b(26)&&!a.b(30))break;
      if(o==25||o==26)return {0,255};
      if(o==30||(o==27&&api>=47))return {0,250};
      if(o==31)return {0,1};
      break;
    case 120:{
      if(a.n%12||a.n>16*12)break;
      int j=o-o%12;
      if(a.w(j)<750||a.w(j+2)>2250||a.w(j)>a.w(j+4)||a.w(j+4)>a.w(j+2)||
         int8_t(a.b(j+6))<-100||int8_t(a.b(j+6))>100)break;
      if(o==j)return {750,a.w(j+4),2};
      if(o==j+2)return {a.w(j+4),2250,2};
      if(o==j+4)return {a.w(j),a.w(j+2),2};
      if(o==j+6)return {-100,100};
      break;
    }
    case 127:
      if(a.n%3||o%3!=2||a.b(o)>15)break;
      for(int i=0;i<a.n;i+=3)if(i!=o-2&&a.w(i)==a.w(o-2))return {};
      return {0,15};
    case 131:
      if(a.n!=(api==49?12:10)||a.b(6)<1||a.b(6)>12||a.b(8)>1||
         a.b(7)<4||a.w(2)>2250||a.w(2)<1000||a.w(4)<750||a.w(4)>a.w(2))break;
      if(o==7)return {4,64};
      if(o==10&&api==49)return {0,60000,2};
      break;
    case 132:
      if(a.n!=6||a.b(0)>2||a.b(1)>5||o>=6)break;
      for(int i=2;i<6;i++)if(a.b(i)>1)return {};
      if(o==0)return {0,2};
      if(o==1)return {0,5};
      return {0,1};
    case 133:
      if(api>=46&&a.n==2&&!o)return api==46?Limits(0,3599,2):Limits(-300,300,2);
      break;
    case 240:
      if(a.n==4&&!(o%2)&&a.s(0)>=-300&&a.s(0)<=300&&a.s(2)>=-300&&a.s(2)<=300)
        return {-300,300,2};
      break;
    case LedOptions:
      if(api<46||a.n!=5||a.b(0)<5||a.b(0)>100||a.w(1)>359||!a.w(3)||a.w(3)>2000)break;
      if(!o)return {5,100};
      if(o==1)return {0,359,2};
      if(o==3)return {1,2000,2};
      break;
    case PowerProfile:
      if(api<48||!goodPower(a))break;
      if(o==1)return {200,a.w(5),2};
      if(o==3)return {a.w(7),500,2};
      if(o==5)return {a.w(1),a.w(7),2};
      if(o==7)return {a.w(5),a.w(3),2};
      if(o==9)return {0,20000,2};
      if(o==12)return {0,100};
      break;
  }
  return {};
}

// Static notches require a centre strictly above their cutoff. Dynamic low
// passes have a min/max pair. Stage both values, emit a single config block.
struct FilterPair {
  int index=-1,hz[2]{};
  static int find(int off){
    const int starts[]={5,9,13,29,33};
    for(int i:starts)if(off==i||off==i+2)return i;
    return -1;
  }
  bool dynamic()const{return index==29||index==33;}
  bool load(int api,const Block& b,int off){
    index=find(off);
    if(api<45||api>49||index<0||b.n!=(api>=48?56:49))return false;
    if(dynamic()&&!b.d(29)&&!b.d(33)&&!b.b(47))return false;
    hz[0]=b.w(index);hz[1]=b.w(index+2);
    return hz[0]<=1000&&hz[1]<=1000;
  }
  const char* check(int api,const Block& b)const{
    FilterPair prev;
    if(!prev.load(api,b,index)||prev.index!=index)return "未取得完整的滤波配置";
    if(prev.hz[0]==hz[0]&&prev.hz[1]==hz[1])return "尚未修改";
    if(!hz[0]&&!hz[1])return nullptr;
    if(hz[0]<1||hz[1]<1||hz[0]>1000||hz[1]>1000)return "启用需要两个有效的频率";
    if(dynamic()&&hz[0]>=hz[1])return "下限需要小于上限";
    if(!dynamic()&&hz[0]<=hz[1])return "截止频率需要低于中心频率";
    return nullptr;
  }
};

inline Limits osdTailLimits(const OsdInfo& info,const Block& a,int api,int o,int t){
  const int f=info.tail;
  if(a.n!=f+(api>=47?9:api>=46?7:5)||a.b(1)>3||a.b(2)>2||a.b(3)>100||
    a.w(4)>20000||a.w(8)>10000||a.w(info.alerts)!=a.w(info.alerts+3))return {};
  if(t>=32&&t<64&&o==info.alerts+3&&t-32<a.b(info.alerts+2)){
    const int i=t-32;
    if(i==0||i==2||i==3||i==8||i==10||i==11)return {};
    return {0,1,4};
  }
  if(t!=12)return {};
  if(o==f+1)return {1,info.profiles};
  if(o==f+2)return {1,4};
  if(a.b(f+2)>4||(api>=49&&!a.b(f+2)))return {};
  if(o==f+3)return {2,53};
  if(o==f+4)return {2,20};
  if(api>=46&&o==f+5)return {0,100,2};
  if(api>=47&&o==f+7)return {-130,0,2};
  return {};
}
