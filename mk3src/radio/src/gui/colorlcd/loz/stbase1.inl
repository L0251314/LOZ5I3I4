// SPDX-License-Identifier: GPL-2.0-or-later
  void banner(int x,int y,int w,const char* label,const char* value,Color color=white){
    text(x,y,w,label,15,muted);text(x,y+27,w,value,19,color);
  }
  void flightOverview(){
    auto& a=bf.b[108];auto& p=bf.b[130];auto& s=bf.status;
    horizon(190,126,285,209,a.s(0),a.s(2),a.has(0,6));
    text(209,148,245,a.has(0,6)?Fmt("HDG    %d°",a.s(4)):Fmt("HDG    --"),15,primary,Center);
    text(198,314,267,a.has(0,6)?Fmt("R    %s°       P    %s°",dec(a.s(0)).s,dec(a.s(2)).s):Fmt("--"),15,white,Center);
    box(485,126,301,209,panel,15);
    banner(500,148,147,"飞控名称",bf.b[Craft].b(1)?craft():bf.b[10].n?keyText(bf.b[10]):Fmt("--"));
    banner(652,148,120,"电池",p.has(9,2)&&p.b(0)?dec(p.w(9),2," V"):Fmt("--"));
    banner(500,215,146,"PID 循环",s.cycle?Fmt("%d Hz",1000000/s.cycle):Fmt("--"));
    banner(652,215,120,"CPU 负载",Fmt("%d%%",s.cpu));
    banner(500,279,146,"PID / Rate",Fmt("%d  /  %d",s.pid+1,s.rate+1));
    banner(652,279,120,"I2C 错误",Fmt("%d",s.errors),s.errors?amber:white);
    auto c=s.disabled?amber:green;
    box(190,346,596,62,mix(panel,c,17),12);
    icon(s.disabled?IC(warn):IC(shield),220,377,24,c);
    text(247,364,488,s.disabled?"存在解锁限制":"未报告解锁限制",17,c);
    text(247,390,487,s.disabled?"查看飞控返回的限制原因":"仍需人工检查机体、环境与遥控设置",15,muted);
    icon(IC(next),759,377,18,c);hit(190,346,596,62,BfGroup,1);
  }
  void boardList(){
    auto& a=bf.b[4];int off=0;
    char chip[32]{},name[32]{},vendor[32]{};
    if(!getBoard(a,chip,name,vendor,off)){requestRow("主板信息",4);return;}
    row("飞控标识",keyText(a,0,4),seeOnly,4);
    row("编译目标",*chip?chip:"未命名",seeOnly,4);
    row("主板",*name?name:"未命名",seeOnly,4);
    row("厂商",*vendor?vendor:"--",seeOnly,4);
    auto& m=bf.b[Mcu];
    if(m.n>=3&&m.has(2,m.b(1)))row("MCU",keyText(m,2,m.b(1)),seeOnly,Mcu);
    else vrow("MCU 编号",4,off);
    vrow("陀螺仪采样",4,off+2,2," Hz");
    vrow("主板修订",4,4,2);vrow("配置状态",4,off+1);
    if(a.has(off+4,4))row("配置问题",Fmt("0x%08lX",(unsigned long)a.d(off+4)),seeOnly,4);
    vrow("SPI 设备",4,off+8);vrow("I2C 设备",4,off+9);
    auto& b=bf.b[5];
    if(b.n>=26){
      row("构建日期",keyText(b,0,11),seeOnly,5);row("构建时间",keyText(b,11,8),seeOnly,5);
      row("构建修订",keyText(b,19,7),seeOnly,5);
    }
    if(bf.b[Release].n>2)row("发行名称",keyText(bf.b[Release],2),seeOnly,Release);
  }
  void listHardware(){
    auto& a=bf.b[ActiveSensors];
    const int order[]={5,0,1,2,4,6,7};
    int limit=bf.api>=49?7:bf.api>=47?6:bf.api==46?5:4;
    for(int i=0;i<limit;i++){
      int bit=order[i];bool valid=bf.status.sensors&(1<<bit);
      Fmt s=valid?Fmt("已检测"):Fmt("未检测");
      if(a.has(i)&&valid&&a.b(i)!=255)s=Fmt("已检测    ID %d",a.b(i));
      row(sensorName(bit),s,seeOnly,a.has(i)?ActiveSensors:150);
    }
    auto& g=bf.b[ActiveGyro];
    if(g.b(0)>0&&g.b(0)<8&&g.has(1,g.b(0))){
      for(int j=0;j<g.b(0);j++)vrow(Fmt("陀螺仪 %d   /   硬件 ID",j+1),ActiveGyro,1+j);
    }
    for(int i=0;i<bf.b[96].n&&i<6;i++)vrow(Fmt("%s  /  配置 ID",sensorName(order[i+1])),96,i);
  }
  void general(){
    auto& s=bf.status;
    int k=st.sub;
    if(st.index==BOverview){
      if(k==1){
        row("解锁标志",Fmt("0x%08lX",(unsigned long)s.disabled),seeOnly,150);
        if(s.disabled){
          for(int i=0;i<32;i++)if(s.disabled&(uint32_t(1)<<i))
            row(Fmt("标志 %02d",i+1),flagName(i,bf.api),"排查后重新读取，禁止通过此处绕过",150);
        }else row("飞控未报告限制","仍需飞前检查",seeOnly,150);
        vrow("飞控油门",105,6,2," us");
        vrow("最大解锁倾角",61,2,1,"°",risky);
        vrow("自动上锁延时",61,0,1," s",risky);
        row("需要重启",s.reboot?"是":"否",seeOnly,150);
        row("提示","飞控状态为快照",seeOnly);
      }else if(k==2)boardList();
      else{
        for(int i=0;i<8;i++)row(sensorName(i),s.sensors&(1<<i)?"已检测":"未报告",seeOnly,150);
        row("循环时间",Fmt("%d us",s.cycle),seeOnly,150);
        row("CPU 温度",s.temp<=0?Fmt("--"):Fmt("%d °C",s.temp),seeOnly,150);
        profileRow(0);profileRow(1);
        if(bf.api>=48)profileRow(2);
      }
    }else if(st.index==BSetup){
      if(k==0){
        row("固件",versionName(bf),seeOnly,3);
        actionRow("飞控名称",craft(),JumpSection,BConfig*10+3);
        auto& uid=bf.b[160];
        if(validUid(uid))row("飞控唯一标识",Fmt("...%02X%02X%02X%02X",uid.b(8),uid.b(9),uid.b(10),uid.b(11)),seeOnly,160);
        else requestRow("飞控唯一标识",160);
        actionRow("模式与开关","查看范围",JumpSection,BModes*10);
        actionRow("端口与外设","串口设置",JumpSection,BPorts*10);
        actionRow("加载飞控信息","版本与硬件",JumpSection,BOverview*10+2);
        row("恢复默认设置","需 USB",risky);
        row("重启飞控","需 USB",risky);
      }else if(k==1)listHardware();
      else if(k==2){
        for(int i=0;i<3;i++)vrow(Fmt("板载方向   %s",axisTitle(i)),38,i*2,2,"°",risky,0,true);
        vrow("陀螺仪方向",126,0,1,"",risky);vrow("加速度计方向",126,1,1,"",risky);
        vrow("磁力计方向",126,2,1,"",risky);
        if(bf.api>=46)field("磁偏角",133,0,2);
        field("俯仰微调",240,0,2);field("横滚微调",240,2,2);
        if(bf.api>=47)for(int i=0;i<3;i++)vrow(Fmt("磁力计方向   %s",axisTitle(i)),126,5+i*2,2,"°",risky,1,true);
      }else{
        row("加速度计校准","需 USB",risky);row("磁力计校准","需 USB",risky);
        row("重置姿态","需 USB",risky);
        actionRow("查看当前姿态","飞前状态",JumpSection,BOverview*10);
        field("俯仰微调",240,0,2);
        field("横滚微调",240,2,2);
      }
    }
  }
  Fmt portValue(int k)const{
    if(!portSetting(k))return Fmt("--");
    auto& b=bf.b[k];
    if(b.n)return keyText(b,int(strlen(settingName(k)))+3);
    return Fmt("%s",bf.busy()&&b.state==Block::Empty?"读取中":apiMessage(b));
  }
  void portAssignments(bool mav){
    if(mav){
      for(int i=0;i<3;i++){
        namedPort(Fmt("遥测 %d   /   协议",i+1),ProtoA+i);
        namedPort(Fmt("遥测 %d   /   串口",i+1),TeleA+i);
        namedPort(Fmt("遥测 %d   /   波特率",i+1),SpeedA+i);
      }
    }else if(!st.sub){
      const char* const labels[]={"接收机","GPS","图传","OSD","电调传感器","MSP 1","MSP 2","MSP 3"};
      for(int i=RxPort;i<=MspC;i++)namedPort(labels[i-RxPort],i);
      for(int i=0;i<3;i++){
        namedPort(Fmt("遥测 %d   /   串口",i+1),TeleA+i);
        namedPort(Fmt("遥测 %d   /   协议",i+1),ProtoA+i);
      }
      namedPort("OSD 文本",TextPort);namedPort("测距仪",RangePort);
      namedPort("光流",FlowPort);namedPort("相机",CameraPort);namedPort("云台",GimbalPort);
    }else{
      namedPort("GPS",GpsBaud);namedPort("OSD 文本",TextSpeed);
      for(int i=0;i<3;i++)namedPort(Fmt("MSP %d",i+1),MspSpeedA+i);
      for(int i=0;i<3;i++)namedPort(Fmt("遥测 %d",i+1),SpeedA+i);
    }
  }
  void ports(){
    auto& full=bf.b[PortsV2];auto& old=bf.b[54];
    bool v2=full.n>1&&full.n==1+9*full.b(0);auto& b=v2?full:old;
    int n=v2?full.b(0):old.n%7==0?old.n/7:0;
    if(st.index==BPorts&&st.sub==2){
      actionRow("串口分配","选择端口或功能",JumpSection,BPorts*10);
      row("MSP 连接","无线管理",noWire);
      row("MSP 位宽",v2?"32 bit":"16 bit",seeOnly);
      if(bf.api==49){
        row("API 1.49","按用途查询","此版本串口功能位恒为零，使用具名参数");
        row("NONE","未分配","无法读取的参数不视为闲置串口");
      }else row("波特率顺序","MSP / GPS / 遥测","显示协议返回的三项速度");
      actionRow("MAVLink","查看识别结果",JumpSection,BMav*10);
      return;
    }
    bool mav=st.index==BMav;
    if(mav&&st.sub==1){
      auto& a=bf.b[36];
      if(a.n==4)row("飞控遥测",a.d(0)&1024?"已启用":"未启用",risky,36);
      row("当前传输","MSP / CRSF",seeOnly);
      row("MAVLink 连接","需独立数传","本系统未建立 MAVLink 传输");
      row("任务上传","需独立数传",needUsb);
      return;
    }
    if(bf.api>=49){portAssignments(mav);return;}
    if(!n){requestRow("串口列表",PortsV2);return;}
    for(int i=0;i<n&&i<32;i++){
      int off=v2?1+9*i:7*i;
      auto f=v2?b.d(off+1):b.w(off+1);
      int p=off+(v2?5:3);
      auto name=portName(b.b(off));
      auto value=mav?Fmt("%s",(f&512)?"MAVLink":"未分配 MAVLink"):!st.sub?portFlags(f,bf.api):
        Fmt("%s / %s / %s",baud(b.b(p)),baud(b.b(p+1)),baud(b.b(p+2)));
      if(v2&&PortRoute::editable(bf.api,b,i))actionRow(name,value,OpenPort,i,PortsV2);
      else row(name,value,!v2?"旧格式缺少完整功能位，请刷新或用 USB":
          b.b(off)==20?"保留 USB 的 MSP 配置":(f&64)?"保护当前接收机与遥测通路":
          "复合功能或非标准端口，需通过 USB 核对",v2?PortsV2:54);
    }
  }
  void configuration(){
    int k=st.sub;
    auto& a=bf.b[90];
    if(!k){
      auto& m=bf.b[42];
      if(m.n)row("混控类型",m.b(0)==3?Fmt("QUAD X"):Fmt("ID %d",m.b(0)),risky,42);
      else requestRow("混控类型",42);
      vrow("偏航方向反转",42,1,1,"",risky);
      if(a.has(3))row("电机协议",motorProtocol(a.b(3)),risky,90);
      vrow("PID 循环分母",90,1,1,"",risky);
      vrow("自动上锁延时",61,0,1," s",risky);
      vrow("最大解锁倾角",61,2,1,"°",risky);
      if(bf.api>=47)vrow("首次解锁校准",61,3,1,"",risky);
      vrow("电机空转值",90,6,2,"%",risky,2);
      actionRow("飞控安装方向","查看设置",JumpSection,BSetup*10+2);
      actionRow("接收机设置","查看配置",JumpSection,BReceiver*10+1);
      actionRow("GPS 设置","查看配置",JumpSection,BGps*10+1);
    }else if(k==1){
      auto& f=bf.b[36];if(f.n!=4){requestRow("功能开关",36);return;}
      const char* const features[]={"PPM","UDP 接收","空中加速度计校准","串行接收机","电机停转","舵机云台",
        "软件串口","GPS","光流","测距仪","遥测",nullptr,"3D 模式","PWM 接收机","MSP 接收机","RSSI ADC",
        "LED 灯带","Dashboard","OSD",nullptr,"通道转发","应答器","Air Mode",nullptr,nullptr,"SPI 接收机",nullptr,
        "ESC 传感器","反重力"};
      for(int i=0;i<29;i++){
        if(!features[i]||(i==1&&bf.api<47)||(i==8&&bf.api<47))continue;
        if(featureBit(i,bf.api))field(features[i],36,0,4,"",i);
        else row(features[i],f.d(0)&(uint32_t(1)<<i)?"开启":"关闭",risky,36);
      }
    }else if(k==2){
      auto& b=bf.b[184];if(b.n!=9){requestRow("蜂鸣器",184);return;}
      field("DShot 蜂鸣音",184,4);
      const char* const sounds[]={"陀螺仪校准","接收机失联","失联降落","锁定","解锁","GPS 定位解锁","电压严重偏低",
        "电压偏低","GPS 状态","接收机触发","加速度计校准","校准失败","就绪","多重提示","重复上锁","解锁中",
        "开机提示","USB 连接",nullptr,"反乌龟模式","摄像头打开","摄像头关闭","未定位解锁"};
      for(int i=0;i<23;i++)if(sounds[i]){
        if(beeperBit(i))field(sounds[i],184,0,4,"",i);
        else row(sounds[i],b.d(0)&(1u<<i)?"静音":"鸣响",risky,184);
      }
      field("DShot 开关蜂鸣",184,5,4,"",9);
    }else if(k==3){
      nameField("飞控名称",Craft);nameField("飞手名称",Pilot);
      nameField("PID 组名",PidTitle);nameField("Rate 组名",RateTitle);
      if(bf.api>=48)nameField("电池组名称",PowerTitle);
      if(bf.api>=47)for(int j=0;j<4;j++)nameField(Fmt("OSD 自定义消息 %d",j+1),Msg0+j);
    }else{
      vrow("电机 PWM 频率",90,4,2," Hz",risky);
      vrow("陀螺仪高量程",90,11,1,"",risky);
      vrow("校准运动阈值",90,12);vrow("校准时长",90,13,2);
      vrow("偏航偏移",90,15,2,"",risky,0,true);
      vrow("溢出检查",90,17);vrow("调试模式",90,18);vrow("调试模式数量",90,19);
      vrow("3D 死区下限",124,0,2," us",risky);vrow("3D 死区上限",124,2,2," us",risky);
      vrow("3D 中立值",124,4,2," us",risky);
    }
  }
