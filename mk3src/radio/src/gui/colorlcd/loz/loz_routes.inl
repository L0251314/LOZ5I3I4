// SPDX-License-Identifier: GPL-2.0-or-later
// Included inside namespace loz. All indexes below refer to the live FC tables.
inline int auxCount(const Block& rc){
  if(!goodRead(105,rc))return 0;
  int n=rc.n/2-4;return n>14?14:n;
}
inline int modeIndex(const Block& ids,int id){
  for(int i=0;i<ids.n;i++)if(ids.b(i)==id)return i;
  return -1;
}
inline bool ordinaryMode(int id){
  switch(id){
    case 1:case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 11:
    case 13:case 15:case 19:case 20:case 28:case 30:case 32:case 33:case 34:
    case 35:case 37:case 39:case 40:case 41:case 42:case 43:case 44:case 47:
    case 48:case 51:case 52:case 53:case 54:return true;
    default:return false;
  }
}
struct ModeRoute {
  int slot=-1,id=0,aux=0,low=32,high=48,logic=0;
  bool remove=false;
  static bool validTable(const Block* all){
    const auto& a=all[34];const auto& x=all[238];const auto& ids=all[119];
    if(!goodRead(34,a)||!goodRead(238,x)||x.b(0)!=a.n/4||!ids.n||ids.b(0))return false;
    for(int i=0;i<ids.n;i++)if(modeIndex(ids,ids.b(i))!=i)return false;
    for(int i=0;i<x.b(0);i++){
      if(a.b(i*4)!=x.b(1+i*3)||x.b(2+i*3)>1||a.b(i*4+2)>48||a.b(i*4+3)>48)return false;
    }
    return true;
  }
  static bool empty(const Block* all,int i){
    return all[34].has(4*i,4)&&all[34].d(4*i)==0&&all[238].has(1+3*i,3)&&!all[238].w(2+3*i);
  }
  static int freeSlot(const Block* all){
    if(validTable(all))for(int i=0;i<all[34].n/4;i++)if(empty(all,i))return i;
    return -1;
  }
  static bool usableMode(const Block* all,int id){
    if(!ordinaryMode(id)||modeIndex(all[119],id)<0)return false;
    // Do not silently alter a mode used as the source of a linked condition.
    for(int j=3;j<all[238].n;j+=3)if(all[238].b(j)==id)return false;
    return true;
  }
  static bool protectedAux(const Block* all,int ch){
    for(int j=0;j<all[34].n;j+=4){
      const auto& a=all[34];int id=a.b(j);
      if((id==0||id==36||id==27||id==45||id==50)&&a.b(j+1)==ch&&a.b(j+2)<a.b(j+3))return true;
    }
    return false;
  }
  bool load(const Block* all,int i,int newId=-1){
    if(!validTable(all)||i<0||i>=all[34].n/4||all[238].b(3+3*i))return false;
    const auto& a=all[34];slot=i;remove=false;
    if(empty(all,i)){
      id=newId;
      if(id<0)for(int j=0;j<all[119].n;j++){
        if(usableMode(all,all[119].b(j))){id=all[119].b(j);break;}
      }
      low=32;high=48;logic=0;aux=0;
      while(aux<auxCount(all[105])&&protectedAux(all,aux))++aux;
    }else{
      id=a.b(4*i);aux=a.b(4*i+1);low=a.b(4*i+2);high=a.b(4*i+3);logic=all[238].b(2+3*i);
      if(low>=high||newId>=0)return false;
    }
    return usableMode(all,id)&&aux<auxCount(all[105]);
  }
  const char* check(const Block* all)const{
    if(!validTable(all)||slot<0||slot>=all[34].n/4)return "范围或扩展表不完整";
    const auto& a=all[34];int o=4*slot,j=1+slot*3;
    bool isNew=empty(all,slot);
    if(!isNew&&(!usableMode(all,a.b(o))||all[238].b(j+2)||a.b(o+2)>=a.b(o+3)))return "受保护或已链接的条件";
    if(remove)return isNew?"空位置没有可移除项":nullptr;
    if(!usableMode(all,id))return "该模式未启用或涉及安全联动";
    if(aux<0||aux>=auxCount(all[105]))return "请选择飞控实际回传的 AUX";
    if(protectedAux(all,aux))return "此 AUX 已用于解锁或保护";
    if(low<0||low>=high||high>48||logic<0||logic>1)return "范围无效";
    for(int t=0;t<a.n;t+=4)if(t!=o&&a.b(t)==id&&a.b(t+1)==aux&&a.b(t+2)==low&&a.b(t+3)==high)return "相同条件已存在";
    if(!isNew&&a.b(o)==id&&a.b(o+1)==aux&&a.b(o+2)==low&&a.b(o+3)==high&&all[238].b(j+1)==logic)return "尚未修改";
    return nullptr;
  }
  void encode(uint8_t* out)const{
    out[0]=uint8_t(slot);
    if(remove){memset(out+1,0,6);return;}
    out[1]=id;out[2]=aux;out[3]=low;out[4]=high;out[5]=logic;out[6]=0;
  }
};
inline bool hwUart(int api,int id){
  return (api<=46?(id>=0&&id<=9):(id>=50&&id<=65))||(api>=46&&id==40);
}
struct PortChoice {uint32_t mask;const char* name;uint8_t first;};
static constexpr PortChoice portChoices[]={
  {0,"关闭",45},{1,"MSP",45},{131073,"MSP + DisplayPort",45},{2,"GPS",45},
  {1024,"ESC 传感器",45},{2048,"SmartAudio",45},{8192,"IRC Tramp",45},
  {512,"MAVLink",45},{32,"SmartPort",45},{4,"FrSky Hub",45},{8,"HoTT",45},
  {16,"LTM",45},{4096,"iBUS",45},{16384,"RC Device",45},{32768,"LiDAR TF",45},
  {65536,"FrSky OSD",45},{262144,"云台",47},{524288,"LiDAR NL",48},{1048576,"OSD TEXT",48}
};
static constexpr int portChoicesN=sizeof(portChoices)/sizeof(*portChoices);
inline int portChoice(uint32_t mask,int api){
  for(int i=0;i<portChoicesN;i++)if(portChoices[i].mask==mask&&api>=portChoices[i].first)return i;
  return -1;
}
struct PortRoute {
  int index=-1,choice=0,speed[3]={5,5,0};
  static bool validTable(int api,const Block& b){
    if(api<45||api>48||!goodRead(PortsV2,b))return false;
    for(int i=1;i<b.n;i+=9){
      for(int j=1;j<i;j+=9)if(b.b(j)==b.b(i))return false;
      if(b.b(i)==20&&!(b.d(i+1)&1))return false;
    }
    return true;
  }
  static bool editable(int api,const Block& b,int i){
    if(!validTable(api,b)||i<0||i>=b.b(0))return false;
    int o=1+9*i;
    if(!hwUart(api,b.b(o))||portChoice(b.d(o+1),api)<0)return false;
    for(int k=5;k<=8;k++)if(b.b(o+k)>15)return false;
    return true;
  }
  bool load(int api,const Block& b,int i){
    if(!editable(api,b,i))return false;
    int o=1+i*9;index=i;choice=portChoice(b.d(o+1),api);
    for(int k=0;k<3;k++)speed[k]=b.b(o+5+k);
    return true;
  }
  int baudSlot()const{
    if(choice<0||choice>=portChoicesN)return -1;
    auto mask=portChoices[choice].mask;
    if(mask&1)return 0;
    if(mask==2)return 1;
    if(mask&(4|8|16|32|512|4096))return 2;
    return -1;
  }
  const char* check(int api,const Block& b,int& move)const{
    move=-1;
    if(!editable(api,b,index)||choice<0||choice>=portChoicesN||portChoices[choice].first>api)return "端口或协议不支持";
    auto mask=portChoices[choice].mask;
    int o=1+9*index;bool changed=b.d(o+1)!=mask;
    for(int k=0;k<3;k++){
      if(speed[k]==b.b(o+5+k))continue;
      if(baudSlot()!=k||speed[k]<(k==2?0:1)||speed[k]>15)return "波特率不适用于此功能";
      changed=true;
    }
    if(!changed)return "尚未修改";
    if((mask&1)&&!speed[0])return "MSP 需指定波特率";
    int msp=mask&1;
    for(int i=0;i<b.b(0);i++)if(i!=index){
      auto other=b.d(2+9*i);
      if(other&1)msp++;
      const uint32_t vtx=2048|8192|131072;
      const uint32_t lidar=32768|524288;
      if((other&mask&~1u)||((other&vtx)&&(mask&vtx))||((other&lidar)&&(mask&lidar))){
        if(move>=0||other!=mask||!editable(api,b,i))return "功能冲突，请先处理其他端口";
        move=i;
      }
    }
    if(!msp||msp>3)return "需要保留 1 至 3 个 MSP 端口";
    return nullptr;
  }
};
// MSP_ADJUSTMENT_RANGES. Four RC rate/expo IDs disappeared in 1.48. Keep
// the user-visible function tied to the version, not to a shared row number.
inline int lastAdjustment(int api){return api<47?34:api==47?35:33;}
inline const char* adjustmentName(int id,int api){
  static const char* const names[]={"NONE","RC RATE","RC EXPO","THROTTLE EXPO","PITCH ROLL RATE","YAW RATE",
    "PITCH ROLL P","PITCH ROLL I","PITCH ROLL D","YAW P","YAW I","YAW D","RATE PROFILE","PITCH RATE","ROLL RATE",
    "PITCH P","PITCH I","PITCH D","ROLL P","ROLL I","ROLL D","RC RATE YAW","PITCH ROLL F","FF TRANSITION",
    "HORIZON STRENGTH","ROLL RC RATE","PITCH RC RATE","ROLL RC EXPO","PITCH RC EXPO","PID AUDIO",
    "PITCH F","ROLL F","YAW F","OSD PROFILE","LED PROFILE","LED DIMMER","MASTER MULTIPLIER","BATTERY PROFILE"};
  if(id<0||id>lastAdjustment(api))return "UNKNOWN";
  return names[api>=48&&id>=25?id+4:id];
}
struct AdjRoute {
  int slot=-1,control=0,source=0,low=32,high=48,type=1,center=0,scale=0;
  bool remove=false,fresh=false;
  static bool blank(const Block& a,int off,int step){
    if(!a.has(off,step))return false;
    for(int j=0;j<step;j++)if(a.b(off+j))return false;
    return true;
  }
  static int freeSlot(const Block& a,int api){
    int step=numAdjustmentBytes(api);
    if(a.n%step||a.n>30*step)return -1;
    for(int i=0;i<a.n;i+=step)if(blank(a,i,step))return i/step;
    return -1;
  }
  bool load(const Block* b,int api,int ix){
    int step=numAdjustmentBytes(api);
    const auto& a=b[52];
    if(ix<0||ix>=30||a.n%step||a.n>30*step||!a.has(ix*step,step)||
       !ModeRoute::validTable(b)||auxCount(b[105])<2)return false;
    slot=ix;remove=false;int j=slot*step;fresh=blank(a,j,step);
    if(fresh){
      low=32;high=48;center=scale=0;type=1;control=0;
      while(control<auxCount(b[105])&&ModeRoute::protectedAux(b,control))control++;
      source=control+1;
      while(source<auxCount(b[105])&&ModeRoute::protectedAux(b,source))source++;
      return source<auxCount(b[105]);
    }
    control=a.b(j+1);low=a.b(j+2);high=a.b(j+3);type=a.b(j+4);source=a.b(j+5);
    center=step==10?a.w(j+6):0;scale=step==10?a.w(j+8):0;
    return !a.b(j)&&type>0&&type<=lastAdjustment(api)&&low<high&&high<=48;
  }
  const char* check(const Block* b,int api)const{
    AdjRoute before;if(!before.load(b,api,slot))return "缺少有效的调整表与模式表";
    if(remove)return before.fresh?"位置已空":nullptr;
    if(type<1||type>lastAdjustment(api))return "调整功能与版本不符";
    int n=auxCount(b[105]);
    if(control<0||control>=n||source<0||source>=n||source==control)return "请选择两个不同的 AUX";
    if(ModeRoute::protectedAux(b,control)||ModeRoute::protectedAux(b,source))return "不能占用解锁或保护开关";
    if(low<0||low>=high||high>48)return "调整范围无效";
    if(center<0||center>65535||scale<0||scale>65535||(api<48&&(center||scale)))return "扩展值超出范围";
    if((before.center!=center||before.scale!=scale)&&(center||scale))return "切换功能请先清除非默认比例";
    if(type!=before.type&&(center||scale))return "新功能需先恢复默认比例";
    if(!before.fresh&&control==before.control&&low==before.low&&high==before.high&&source==before.source&&
      type==before.type&&center==before.center&&scale==before.scale)return "尚未修改";
    int step=numAdjustmentBytes(api);
    const auto& a=b[52];
    for(int i=0;i<a.n;i+=step)if(i!=step*slot&&a.b(i+4)==type&&a.b(i+1)==control&&
      a.b(i+2)<a.b(i+3)&&a.b(i+2)<high&&a.b(i+3)>low)return "同一功能的范围重叠";
    return nullptr;
  }
  void encode(uint8_t* p,int step)const{
    memset(p,0,step);if(remove)return;
    p[1]=control;p[2]=low;p[3]=high;p[4]=type;p[5]=source;
    if(step==10){put16(p+6,center);put16(p+8,scale);}
  }
};
inline bool auxInactive(const Block& rc,int control,int lo,int hi){
  if(control<0||control>=auxCount(rc))return false;
  int v=rc.w(8+2*control);
  if(v<800||v>2200)return false;
  if(v<900)v=900;
  if(v>=2100)v=2099;
  return v<900+lo*25||v>=900+hi*25;
}
inline bool vtxLevels(const Block* all){
  const auto& a=all[88];
  int count=a.b(14);
  if(!count||count>8||a.b(3)<1||a.b(3)>count||a.b(4)||a.b(8)>2)return false;
  for(int i=0;i<count;i++){
    auto& p=all[Power1+i];
    if(!goodRead(Power1+i,p)||!p.b(3)||p.b(3)>12)return false;
    for(int j=4;j<p.n;j++)if(p.b(j)<32||p.b(j)>126)return false;
  }
  return true;
}
