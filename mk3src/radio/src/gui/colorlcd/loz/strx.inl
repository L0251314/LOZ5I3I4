// SPDX-License-Identifier: GPL-2.0-or-later
  void channels(){
    auto& a=bf.b[105];
    if(a.n<8||a.n%2){requestRow("接收机通道",105);listRows();return;}
    int n=bound(a.n/2,0,18);
    st.pages=(n+9)/10;st.turn=bound(st.turn,0,st.pages-1);
    for(int i=0;i<10;i++){
      int k=st.turn*10+i;if(k>=n)break;
      int x=190+i%2*303,y=124+i/2*54;
      int v=a.w(k*2);
      box(x,y,292,50,panel,10);
      text(x+13,y+17,129,rcLabel(k),17,white);
      text(x+139,y+17,138,Fmt("%d us",v),15,muted,Right);
      Color colors[]={0xff8e76,green,blue,gold};
      meter(x+14,y+34,264,5,v-988,1024,k<4?colors[k]:primary);
      box(x+145,y+31,2,11,white);
    }
    text(196,404,585,Fmt("%d 个通道    /    标尺 988 – 2012 us    /    只读",n),15,muted);
  }
  void receiver(){
    auto& a=bf.b[44];
    if(st.sub==1){
      if(a.n){
        const char* provider[]={bf.api==45?"SPEK1024":"NONE","SPEK2048","SBUS","SUMD","SUMH","XBUS","XBUS RJ01","IBUS","JETI EXBUS",
          "CRSF","SRXL","CUSTOM","FPORT","SRXL2","GHST","SPEK1024","MAVLink"};
        row("串行协议",a.b(0)<(bf.api==45?15:bf.api==46?16:17)?provider[a.b(0)]:"其他",risky,44);
      }else requestRow("串行协议",44);
      vrow("最小阈值",44,5,2," us",risky);vrow("摇杆中点",44,3,2," us",risky);
      vrow("最大阈值",44,1,2," us",risky);
      vrow("最小脉宽",44,8,2," us",risky);vrow("最大脉宽",44,10,2," us",risky);
      vrow("Air Mode 激活",44,14,2," us",risky);
      field("FPV 摄像头角度",44,22,1,"°",0,"需要完整串行 CRSF 配置");
      vrow("SPI 协议",44,16,1,"",risky);
      vrow("SPI 通道数",44,21,1,"",risky);
      if(bf.api>=47&&a.has(38)&&a.b(0)!=9)vrow("SPI 模型匹配 ID",44,38,1,"",risky);
      row("飞控接收机绑定","需 USB",risky);
      row("摇杆模拟输入","已禁止",risky);
    }else if(st.sub==2){
      field("横滚与俯仰死区",125,0,1," us");field("偏航死区",125,1,1," us");
      if(bf.api>=47)field("定点死区",125,2,1," us");
      vrow("3D 油门死区",125,3,2," us",risky);field("RSSI 通道",50,0);
    }else if(st.sub==3){
      field("RC 平滑",44,31);field("设定值截止频率",44,25,1," Hz");
      field(bf.api>=47?"油门截止频率":"前馈截止频率",44,26,1," Hz");
      if(bf.api>=47)field("自动系数   油门",44,27);
      field("自动系数   三轴",44,30);
    }else if(st.sub==4){
      auto& m=bf.b[64];if(!m.n){requestRow("通道映射",64);return;}
      for(int i=0;i<m.n&&i<18;i++)row(rcLabel(i),Fmt("CH %d",m.b(i)+1),risky,64);
    }
  }
  void modes(){
    auto& a=bf.b[34];auto& e=bf.b[238];auto& ids=bf.b[119];
    int free=ModeRoute::freeSlot(bf.b);
    if(st.sub==1){
      for(int i=0;i<ids.n&&i<100;i++){
        if(skipMode(ids.b(i)))continue;
        auto title=modeName(bf.b[116],ids,i);
        bool on=boxOn(bf.b[150],i);
        if(free>=0&&ModeRoute::usableMode(bf.b,ids.b(i))&&auxCount(bf.b[105]))
          actionRow(title,on?"激活  /  新增范围":"未激活  /  新增范围",OpenMode,-2-ids.b(i),34);
        else row(title,on?"激活":"未激活",seeOnly,150);
      }
      return;
    }
    if(a.n%4||!a.n){requestRow("模式范围",34);return;}
    if(!st.sub){
      if(!ModeRoute::validTable(bf.b))requestRow("模式逻辑表",238,"范围与逻辑表不匹配，请重新读取");
      else if(!auxCount(bf.b[105]))requestRow("辅助通道",105);
      else if(free>=0)actionRow("新增模式范围","选择模式与拨杆",OpenMode,-1,34);
      else row("新增模式范围","位置已满","移除一条不再使用的范围后可新增");
    }
    for(int j=0;j<a.n;j+=4){
      int mode=a.b(j),i=j/4,t=1+i*3;
      bool hasLink=e.has(t,3)&&e.b(t)==mode&&e.b(t+2)!=0;
      if(skipMode(mode)||(a.b(j+2)>=a.b(j+3)&&!hasLink))continue;
      if(st.sub==2&&!e.has(t,3)){requestRow("关联逻辑",238);return;}
      if(hasLink&&skipMode(e.b(t+2)))continue;
      auto name=Fmt("%02d   %s",i+1,shortMode(mode).s);
      auto value=st.sub==2?Fmt("%s   /   %s",e.b(t+1)?"AND":"OR",hasLink?modeTitle(e.b(t+2)):"无关联"):
        hasLink?Fmt("关联  %s",modeTitle(e.b(t+2))):Fmt("AUX %d    %d – %d",a.b(j+1)+1,900+25*a.b(j+2),900+25*a.b(j+3));
      ModeRoute m;
      if(m.load(bf.b,i))actionRow(name,value,OpenMode,i,34);
      else row(name,value,hasLink?"该范围已链接其他模式，请使用 USB":
        !ModeRoute::validTable(bf.b)?"模式表不完整，请刷新":
        !auxCount(bf.b[105])?"未取得 AUX 通道":ordinaryMode(mode)?"关联逻辑或通道需通过 USB 核对":risky,34);
    }
  }
  void adjustments(){
    auto& a=bf.b[52];int step=numAdjustmentBytes(bf.api);
    if(st.sub==2){
      row("控制通道","调整生效范围","只在这个开关进入范围后启用调整");
      row("调整通道","控制调整量","请与启用开关使用不同的 AUX");
      row("步进","每格 25 us",seeOnly);
      row("支持的功能",Fmt("%d 项",lastAdjustment(bf.api)),"以飞控实际构建为准");
      if(bf.api>=48)row("自定义中心与比例","保留或清除","改变调整功能前需恢复默认比例");
      return;
    }
    if(!a.n||a.n%step){requestRow("调整范围",52);return;}
    int free=AdjRoute::freeSlot(a,bf.api);AdjRoute entry;
    if(free>=0&&entry.load(bf.b,bf.api,free))actionRow("新增调整范围","选择开关与功能",OpenAdjustment,-1,52);
    else row("新增调整范围",free<0?"位置已满":"通道不足","需要完整模式表和两个空闲 AUX");
    for(int j=0;j<a.n;j+=step){
      if(!a.b(j+4)||a.b(j+2)>=a.b(j+3))continue;
      const char* label=adjustmentName(a.b(j+4),bf.api);
      auto value=st.sub?Fmt("AUX %d   /   AUX %d",a.b(j+1)+1,a.b(j+5)+1):
        Fmt("%d – %d us",900+25*a.b(j+2),900+25*a.b(j+3));
      if(entry.load(bf.b,bf.api,j/step))actionRow(label,value,OpenAdjustment,j/step,52);
      else row(label,value,"现有调整表或模式与当前版本不符",52);
    }
  }
  void rescue(){
    const char* labels[]={"最大倾角","返航高度","下降距离","目标地速","油门下限","油门上限","悬停油门",
      "合理性检查","最少卫星数","上升速度","下降速度","未定位允许解锁","高度模式","最小启动距离","初始爬升"};
    const uint8_t off[]={0,2,4,6,8,10,12,14,15,16,18,20,21,22,24};
    const char* units[]={"°"," m"," m"," cm/s"," us"," us"," us","",""," cm/s"," cm/s","",""," m"," m"};
    for(int i=0;i<(bf.api>=46?15:14);i++)
      vrow(labels[i],135,off[i],i==7||i==8||i==11||i==12?1:2,units[i],risky);
  }
  void failsafe(){
    auto& a=bf.b[75];
    if(st.sub==0){
      if(a.n<8){requestRow("失控保护",75);return;}
      int p=a.b(7);
      row("第二阶段",p==0?"降落":p==1?"立即停机":p==2?"GPS 救援":"未知",risky,75);
      vrow("失控延时",75,0,1," s",risky,1);
      vrow("降落时长",75,1,1," s",risky,1);
      vrow("降落油门",75,2,2," us",risky);
      vrow("失控开关模式",75,4,1,"",risky);
      vrow("低油门延时",75,5,2," s",risky,1);
    }else if(st.sub==1){
      auto& x=bf.b[77];if(!x.n||x.n%3){requestRow("失控通道回退",77);return;}
      for(int j=0;j<x.n&&j<54;j+=3){
        int t=x.b(j);
        row(rcLabel(j/3),t==0?Fmt("AUTO"):t==1?Fmt("HOLD"):t==2?Fmt("SET   %d us",x.w(j+1)):Fmt("ID %d",t),risky,77);
      }
    }else rescue();
  }
  void servos(){
    auto& a=bf.b[120];auto& v=bf.b[103];auto& m=bf.b[242];
    if(!st.sub){
      if(!a.n||a.n%12){requestRow("舵机配置",120);return;}
      for(int j=0;j<a.n&&j<12*16;j+=12){
        int i=j/12;
        field(Fmt("舵机 %d   /   最小",i+1),120,j,2," us");
        field(Fmt("舵机 %d   /   中点",i+1),120,j+4,2," us");
        field(Fmt("舵机 %d   /   最大",i+1),120,j+2,2," us");
        field(Fmt("舵机 %d   /   比例",i+1),120,j+6,1,"%");
        row(Fmt("舵机 %d   /   转发",i+1),a.b(j+7)==255?Fmt("关闭"):Fmt("CH %d",a.b(j+7)+1),risky,120);
      }
    }else if(st.sub==1){
      if(!v.n||v.n%2){requestRow("舵机输出",103);return;}
      for(int j=0;j<v.n&&j<32;j+=2)vrow(Fmt("舵机 %d",j/2+1),103,j,2," us",risky);
      row("舵机直接测试","需 USB",risky);
    }else{
      if(!m.n||m.n%7){requestRow("舵机混控",242);return;}
      for(int j=0;j<m.n;j+=7)if(m.b(j+2)!=0)
        row(Fmt("输出 %d    /   源 %d",m.b(j)+1,m.b(j+1)),Fmt("%d%%    %d – %d",int(int8_t(m.b(j+2))),m.b(j+4),m.b(j+5)),risky,242);
      if(!st.rowCount)row("自定义混控","无生效规则",risky,242);
    }
  }
