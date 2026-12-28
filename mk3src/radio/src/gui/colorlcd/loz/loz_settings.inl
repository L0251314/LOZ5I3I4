// SPDX-License-Identifier: GPL-2.0-or-later
// Strict decoder for MSP2_CLI_SETTING_INFO. A single validated value is the
// only payload we can build. No terminal, commands, scripts or text execution.
#include "loz_catalog.inl"
inline int metaPart(int i){return i?Info2+i-1:CustomInfo;}
static constexpr uint8_t uartBindings[]={RxPort,GpsPort,VtxPort,OsdPort,EscPort,
  MspA,MspB,MspC,TeleA,TeleB,TeleC,TextPort,RangePort,FlowPort,CameraPort,GimbalPort};
inline int settingSlot(const char* name){
  for(int k=RxPort;k<=MspSpeedC;k++)if(!strcmp(name,settingName(k)))return k;
  for(auto k:uartBindings)if(!strcmp(name,settingName(k)))return k;
  return !strcmp(name,settingName(TextSpeed))?int(TextSpeed):0;
}
inline bool isBinding(int key){
  for(int k:uartBindings)if(key==k)return true;
  return false;
}
inline bool namedBytes(const Block& b,const char* name,char* dest,unsigned cap){
  if(!validKey(name)||!cap)return false;
  unsigned off=strlen(name)+3;
  if(b.n<=off||b.n-off>=cap||memcmp(b.p,name,off-3)||memcmp(b.p+off-3," = ",3))return false;
  for(unsigned i=off;i<b.n;i++)if(b.p[i]<32||b.p[i]>126)return false;
  memcpy(dest,b.p+off,b.n-off);dest[b.n-off]=0;return true;
}
inline bool serialChoice(int id,const char* value){
  if(id<50||id>65)return false;
  char name[12];snprintf(name,sizeof(name),"UART%d",id-50);
  return !strcmp(name,value);
}
inline bool vcpName(const char* value){
  return !strcmp(value,"VCP")||!strcmp(value,"USB_VCP")||!strcmp(value,"USB");
}
inline const char* portConflict(const Block* b,int key,const char* before,const char* value){
  if(!key)return nullptr;
  char active[30];
  if(key>=MspSpeedA&&key<=MspSpeedC){
    int k=MspA+key-MspSpeedA;
    if(!namedBytes(b[k],settingName(k),active,sizeof(active))||vcpName(active))return "需保留 USB 串口速率";
    if(!strcmp(value,"AUTO"))return "MSP 需要指定速率";
  }
  if(!isBinding(key))return nullptr;
  if(key==RxPort||vcpName(before)||vcpName(value))return "接收机或 USB 端口受保护";
  if(!goodRead(PortsV2,b[PortsV2]))return "没有物理端口列表";
  bool found=false,none=!strcmp(value,"NONE");
  for(int i=1;i<b[PortsV2].n;i+=9)if(serialChoice(b[PortsV2].b(i),value))found=true;
  if(!none&&!found)return "只能选择飞控可用的硬件 UART";
  if(!namedBytes(b[RxPort],settingName(RxPort),active,sizeof(active))||!strcmp(active,"NONE"))
    return "未能核对接收机端口";
  if(!strcmp(active,value)||!strcmp(active,before))return "接收机正在使用此端口";
  int remaining=0;
  for(int k:uartBindings){
    if(k==key)continue;
    if(!namedBytes(b[k],settingName(k),active,sizeof(active))){
      if(b[k].state==Block::Refused)continue; // not built into this target
      return "其他端口未读完，请刷新";
    }
    if(k>=MspA&&k<=MspC&&strcmp(active,"NONE"))remaining++;
    if(none||strcmp(active,value))continue;
    bool mspVideo=(key==VtxPort||key==OsdPort||key==MspA||key==MspB||key==MspC)&&
                  (k==VtxPort||k==OsdPort||k==MspA||k==MspB||k==MspC)&&
                  (!(key>=MspA&&key<=MspC)||!(k>=MspA&&k<=MspC));
    if(!mspVideo)return "该端口已被占用，请先解除原分配";
  }
  if(key>=MspA&&key<=MspC&&none&&!remaining)return "至少保留一个 MSP 端口";
  return nullptr;
}
struct SettingSpec {
  // The maximum metadata size is four 510-byte fragments.
  char info[2041]{},current[48]{};
  int lo=0,hi=0,base=0,choices=0,valuesAt=0,pages=0;
  bool ready=false;
  static bool number(const char* s,int& value){
    if(!s||!*s)return false;
    bool neg=*s=='-';if(neg)s++;
    if(!*s)return false;
    int n=0;
    for(;*s;s++){
      if(*s<'0'||*s>'9'||n>(100000000-(*s-'0'))/10)return false;
      n=n*10+(*s-'0');
    }
    value=neg?-n:n;return true;
  }
  static bool validOption(const char* s){
    if(!s||!*s||*s==' ')return false;
    unsigned n=0;
    for(;s[n];n++){
      char c=s[n];
      if(n>=46||!((c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||
         c=='_'||c=='.'||c=='+'||c=='-'||c=='/'||c==' '))return false;
    }
    return n&&s[n-1]!=' ';
  }
  bool format(int v,char* out,unsigned cap)const{
    if(!ready||v<lo||v>hi||!cap)return false;
    if(!choices){
      int len=snprintf(out,cap,"%d",v);return len>0&&unsigned(len)<cap;
    }
    const char* s=info+valuesAt;
    for(int i=0;i<v;i++)s+=strlen(s)+1;
    if(strlen(s)>=cap)return false;
    strcpy(out,s);return true;
  }
  const char* parse(const Block* b,const char* name){
    ready=false;choices=pages=valuesAt=0;
    if(!allowedName(name))return "此参数尚无无线写入适配";
    if(!strcmp(name,"osd_warnings_pos"))return "保留飞行安全告警的显示与位置";
    if(!namedBytes(b[CustomGet],name,current,sizeof(current)))return "缺少原值或格式不支持";
    unsigned total=b[CustomInfo].w(0),n=0;
    if(!total||total>=sizeof(info))return "未取得完整的参数约束";
    for(int i=0;i<4&&n<total;i++){
      auto& a=b[metaPart(i)];
      if(a.n<3||unsigned(a.w(0))!=total||n+a.n-2>total)return "参数约束分页不完整";
      for(int j=2;j<a.n;j++)if(a.p[j]!=10&&(a.p[j]<32||a.p[j]>126))return "参数约束含无效字符";
      memcpy(info+n,a.p+2,a.n-2);n+=a.n-2;pages++;
    }
    if(n!=total)return "参数约束分页不完整";
    info[n]=0;
    char *pgn=nullptr,*type=nullptr,*minval=nullptr,*maxval=nullptr,*values=nullptr,*def=nullptr;
    char* start=info;
    while(start&&*start){
      char* next=strchr(start,'\n');if(next)*next++=0;
      char* eq=strchr(start,'=');if(!eq)return "参数约束格式无效";
      *eq++=0;
      char** destination=!strcmp(start,"pgn")?&pgn:!strcmp(start,"type")?&type:
        !strcmp(start,"min")?&minval:!strcmp(start,"max")?&maxval:
        !strcmp(start,"values")?&values:!strcmp(start,"default")?&def:nullptr;
      if(!destination||*destination)return "字段类型暂不支持";
      *destination=eq;start=next;
    }
    int group=0;
    if(!type||!number(pgn,group)||group<1||group>65535||!def)return "缺少完整参数说明";
    if(!strcmp(type,"lookup")||!strcmp(type,"bitset")){
      if(!values||minval||maxval||(!strcmp(type,"bitset")&&strcmp(values,"OFF,ON")))return "选项表格式无效";
      valuesAt=int(values-info);base=-1;
      for(char* x=values;x;){
        auto next=strchr(x,',');if(next)*next++=0;
        if(!validOption(x)||choices>=128)return "选项超出可用范围";
        const char* prev=values;
        for(int i=0;i<choices;i++){
          if(!strcmp(x,prev))return "选项表有重复值";
          prev+=strlen(prev)+1;
        }
        if(!strcmp(x,current))base=choices;
        choices++;x=next;
      }
      if(base<0||choices<2)return "当前值不在选项表内";
      lo=0;hi=choices-1;
    }else{
      if(values||!number(minval,lo)||!number(maxval,hi)||lo>=hi)return "数值范围无效或尚未支持";
      bool fit=(!strcmp(type,"uint8")&&lo>=0&&hi<=255)||(!strcmp(type,"int8")&&lo>=-128&&hi<=127)||
        (!strcmp(type,"uint16")&&lo>=0&&hi<=65535)||(!strcmp(type,"int16")&&lo>=-32768&&hi<=32767)||
        (!strcmp(type,"uint32")&&lo>=0)||!strcmp(type,"int32");
      if(!fit||!number(current,base)||base<lo||base>hi)return "类型或当前值与范围不符";
    }
    ready=true;return nullptr;
  }
  const char* check(int val,const char* name,const Block* b)const{
    char v[48];
    if(!format(val,v,sizeof(v)))return "所选值超出范围";
    if(val==base)return "尚未修改";
    if(strlen(name)+3+strlen(v)>70)return "值超出无线写入长度";
    return portConflict(b,settingSlot(name),current,v);
  }
};
