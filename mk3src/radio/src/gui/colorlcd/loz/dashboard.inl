// SPDX-License-Identifier: GPL-2.0-or-later
// Dashboard and radio controls. Passive telemetry is never replaced with test data on target.
  void header(){
    img(20,18,&img_crest,brand());
    img(69,20,&img_word,white);
    hit(12,4,215,48,Go,About);
    const bool link=radio.online();
    if(simulation())tag(235,16,63,"模拟",amber,26);
    const int cx=simulation()?325:260;
    for(int i=0;i<4;i++){
      int h=5+4*i;
      box(cx+i*5,37-h,3,h,link&&radio.air.lq>i*24?brand():dull,1);
    }
    text(cx+29,29,98,link?"CRSF 已连接":internalCrsf()?"等待遥测":"未连接",15,link?white:muted);
    if(link&&radio.air.mode[0]){
      int modeX=simulation()?448:397;
      tag(modeX,16,512-modeX,radio.air.mode,!strcmp(radio.air.mode,"!FS!")?red:muted,26);
    }
    hit(cx-12,3,524-cx,52,Go,Telemetry);
    auto voltage=getBatteryVoltage();
    auto v=voltage>0?dec(voltage,2," V"):Fmt("-- V");
    icon(IC(radio),531,29,24,muted);
    text(552,29,74,v,17,white,Center);
    struct gtm t{};gettime(&t);
    box(640,20,1,17,edge);
    text(657,29,68,Fmt("%02d:%02d",int(t.tm_hour),int(t.tm_min)),19,white,Center);
    ibtn(739,8,46,42,IC(tune),Go,Quick);
    box(18,57,764,1,edge);
  }
  void home(){
    auto& a=radio.air;bool ok=radio.online();
    header();
    box(19,74,420,320,panel,21);
    img(0,85,&img_glow,brand(),66);
    img(-12,81,&img_iso,primary,50);
    rim(19,74,420,320,edge,21);
    img(56,307,&img_shadow,0,209);
    auto art=plane.photo&&photo?&photoDesc:models[plane.body];
    img(11+(422-int(art->header.w))/2,108+(240-int(art->header.h))/2,art);
    text(35,94,255,modelName(),26);
    icon(IC(down),bound(47+tw(modelName(),26),96,276),94,18,muted);
    text(36,119,235,bodyLabel[plane.body],15,primary);
    hit(12,65,276,59,Native,QM_MANAGE_MODELS);
    int tm=timersStates[0].val;
    icon(IC(stopwatch),324,94,18,muted);
    text(340,94,88,timeValue(tm),22,white,Right);
    hit(310,61,133,54,Go,Timers);
    hit(18,126,421,225,Go,Album);
    auto& status=bf.status;
    bool needsCheck=bf.uncertain||bf.dirty;
    Color infoTone=bf.uncertain?red:bf.dirty?amber:bf.usable?primary:dull;
    box(20,355,419,39,needsCheck?mix(ink,infoTone,28):0x20252d,12);
    icon(needsCheck?IC(warn):IC(chip),42,374,18,infoTone);
    if(needsCheck){
      text(61,374,337,bf.uncertain?Fmt("飞控修改状态未知，请用 USB 核对"):
           Fmt("BF  /  %d 项临时改动未保存，点此核对",bf.dirty),15,infoTone);
    }else if(ok&&!radio.groundAllowed()){
      text(61,374,337,"遥控优先 · BF 请求暂停",15,amber);
    }else if(bf.usable&&now-bf.b[150].stamp<18000&&status.valid){
      text(61,374,337,Fmt("BF %s     PID %d   /   RATE %d     %lu s 前",versionName(bf).s,status.pid+1,status.rate+1,(unsigned long)((now-bf.b[150].stamp)/100)),15,white);
    }else{
      text(61,374,331,!ok?"等待接收机回传":bf.identified?"飞控信息已过期，点此重新读取":"点此读取飞控版本与配置组",15,muted);
    }
    icon(IC(next),418,374,18,muted);
    hit(19,352,422,50,Go,Ground);

    const int cx=458;
    box(cx,74,323,320,panel,21);
    rim(cx,74,323,320,edge,21);
    icon(IC(battery),492,103,24,primary);
    text(514,103,146,"动力电池",17,muted);
    int count=cells();
    if(count)tag(712,89,49,Fmt("%dS",count),primary,27);
    else text(655,103,105,"设置电芯",15,dull,Right);
    bool power=ok&&a.volts>0;
    int cell=count&&power?(a.volts*10+count/2)/count:0;
    const bool warn=cell>0&&cell<plane.warning;
    Fmt pack=power?dec(a.volts):Fmt("--.-");
    text(477,151,161,pack,50,warn?red:white);
    text(483+bound(tw(pack,50),8,156),162,25,"V",22,muted);
    text(646,139,114,cell?dec(cell,2," V"):Fmt("-- V"),22,cell?white:dull,Right);
    text(646,166,114,plane.cells?"单节均值":count?"单节均值 · BF":"单节均值",13,dull,Right);
    int capacity=plane.capacity?plane.capacity:(bf.usable&&bf.b[130].has(1,2)&&now-bf.b[130].stamp<18000?bf.b[130].w(1):0);
    bool useCapacity=capacity&&a.mah>=0;
    int pct=useCapacity?bound(int((int64_t(capacity)-a.mah)*100/capacity),0,100):a.percent;
    for(int i=0;i<25;i++){
      bool bright=ok&&pct>=0&&i*4<pct;
      box(481+11*i,193,8,8,bright?(warn?red:brand()):0x373d47,2);
    }
    auto amount=ok&&a.mah>=0?(capacity?Fmt("%d / %d mAh",a.mah,capacity):Fmt("%d mAh",a.mah)):Fmt("-- mAh");
    text(481,222,186,amount,17,muted);
    text(649,222,111,pct>=0&&ok?Fmt("%d%%",pct):Fmt("--%s","%"),17,warn?red:white,Right);
    hit(cx+3,75,314,160,Go,Pack);
    box(480,246,279,1,edge);
    dataCell(481,271,135,"链路质量",ok?Fmt("%d",a.lq):Fmt("--"),"%",ok&&a.lq<80?amber:white);
    dataCell(636,271,123,"接收信号",ok&&a.rssi<0?Fmt("%d",a.rssi):Fmt("--"),"dBm");
    dataCell(481,339,138,statNames[plane.stat],statVal(plane.stat),statUnit(plane.stat));
    dataCell(636,339,123,"电流",ok&&a.current>=0?dec(a.current):Fmt("--"),"A");
    hit(cx+3,247,314,145,Go,Telemetry);
  }
  void horizon(int x,int y,int w,int h,int roll,int pitch,bool live){
    box(x,y,w,h,0x10151e,15);
    int mid=x+w/2,level=y+h/2;
    int a=bound(roll,-800,800),v=bound(pitch,-500,500);
    auto slope=a*0.00174532925f;
    float cs=cosf(slope),sn=-sinf(slope);
    int length=(w<h?w:h)/2-13;
    int shift=bound(v*length/800,-length/2,length/2);
    for(int j=-3;j<=3;j++){
      int offset=shift+int(j*length*.22f);
      if(abs(offset)>length-6)continue;
      int half=j?length/(abs(j)==2?4:6):int(sqrtf(float(length*length-offset*offset)));
      int xx=mid-int(offset*sn),yy=level+int(offset*cs);
      line(xx-int(half*cs),yy-int(half*sn),xx+int(half*cs),yy+int(half*sn),j?0x647384:live?white:edge,j==0?2:1);
    }
    line(mid-54,level,mid-18,level,primary,3);line(mid+18,level,mid+54,level,primary,3);
    line(mid-18,level,mid,level+10,primary,3);line(mid,level+10,mid+18,level,primary,3);
    box(mid-3,level-3,6,6,primary,3);
    if(!live)tag(mid-54,level+29,108,"无姿态数据",dull,28);
  }
  void instruments(){
    header();auto& a=radio.air;
    bool linked=radio.online(),pose=linked&&a.pitch!=AirStats::none&&a.roll!=AirStats::none;
    horizon(20,76,361,251,pose?a.roll:0,pose?a.pitch:0,pose);
    text(34,99,168,pose?dec(a.roll,1,"°"):Fmt("--"),19);
    text(192,99,173,pose?dec(a.pitch,1,"°"):Fmt("--"),19,white,Right);
    text(36,304,330,pose&&a.yaw!=AirStats::none?Fmt("YAW    %s",dec(a.yaw,1,"°").s):Fmt("YAW    --"),17,primary,Center);
    hit(20,76,361,250,Go,Telemetry);
    box(20,339,361,55,panel,14);icon(IC(quad),49,366,24,primary);
    text(72,366,202,modelName(),22);
    text(274,366,86,linked&&a.mode[0]?a.mode:"--",17,muted,Right);
    hit(20,339,361,55,Go,Models);
    box(395,76,385,318,panel,18);
    dataCell(419,100,167,"动力电压",linked&&a.volts>0?dec(a.volts):Fmt("--"),"V",primary,34);
    dataCell(610,100,152,"计时器 1",timeValue(timersStates[0].val),"",white,30);
    dataCell(419,180,167,"电流",a.current>=0?dec(a.current):Fmt("--"),"A");
    dataCell(610,180,152,"消耗",a.mah>=0?Fmt("%d",a.mah):Fmt("--"),"mAh");
    dataCell(419,256,167,"链路质量",linked?Fmt("%d",a.lq):Fmt("--"),"%");
    dataCell(610,256,152,"接收信号",a.rssi<0?Fmt("%d",a.rssi):Fmt("--"),"dBm");
    dataCell(419,333,167,statNames[plane.stat],statVal(plane.stat),statUnit(plane.stat));
    int second=plane.stat==2?0:2;
    dataCell(610,333,152,statNames[second],statVal(second),statUnit(second));
    hit(395,76,385,318,Go,Telemetry);
  }
  void modelList(){
    top("模型","MODEL   /   当前模型",false);
    box(20,70,760,111,panel,16);
    img(21,73,minis[plane.body]);
    text(207,107,305,Fmt("%.*s",int(LEN_MODEL_NAME),g_model.header.name),26);
    text(207,139,345,Fmt("%s    /    %s",bodyName[plane.body],modelFile),15,muted);
    hit(21,70,494,110,Go,Album);
    btn(577,98,179,50,"切换与新建模型",Native,QM_MANAGE_MODELS,0,true);
    static const MenuItem m[]={
      {IC(quad),"模型设置","射频模块、对频与计时器",Native,QM_MODEL_SETUP},
      {IC(image),"机图与电池","按机型保存首页偏好",Go,Album},
      {IC(radio),"摇杆输入","输入源、权重与曲线",Native,QM_MODEL_INPUTS},
      {IC(layers),"混控","通道分配与开关映射",Native,QM_MODEL_MIXES},
      {IC(tune),"通道输出","行程、反向与中立值",Native,QM_MODEL_OUTPUTS},
      {IC(signal),"遥测传感器","发现传感器与回传设置",Native,QM_MODEL_TELEMETRY}};
    menuList(m,6,184);
  }
  void systemList(){
    top("系统","LOZ5I3I4    /    TX16S MK3",false);
    static const MenuItem m[]={
      {IC(palette),"个性化","主题色、仪表与首页联动",Go,Appearance},
      {IC(sun),"快捷控制","亮度、音量与常用入口",Go,Quick},
      {IC(gear),"遥控器设置","时间、声音、警告与区域",Native,QM_RADIO_SETUP},
      {IC(radio),"硬件与校准","摇杆、开关与硬件配置",Native,QM_RADIO_HARDWARE},
      {IC(folder),"文件管理","存储卡、音频与模型图片",Native,QM_TOOLS_STORAGE},
      {IC(layers),"高级功能","教练、飞行模式与原生菜单",Go,Advanced},
      {IC(grid),"标准桌面","点底部返回，或长按 TELE",Classic,0},
      {IC(info),"关于与版本","构建信息、协议与许可",Go,About}};
    menuList(m,8);
  }
  void advancedList(){
    top("高级功能","不常用的 EdgeTX 功能");
    static const MenuItem m[]={
      {IC(layers),"飞行模式","多组飞行参数",Native,QM_MODEL_FLIGHTMODES},
      {IC(chart),"曲线","输入与混控曲线",Native,QM_MODEL_CURVES},
      {IC(switches),"逻辑开关","条件与逻辑关系",Native,QM_MODEL_LS},
      {IC(star),"特殊功能","模型专属功能",Native,QM_MODEL_SF},
      {IC(people),"教练模式","双控与训练",Native,QM_RADIO_TRAINER},
      {IC(tune),"全局变量","模型全局参数",Native,QM_MODEL_GVARS},
      {IC(tools),"全局功能","跨模型控制",Native,QM_RADIO_GF},
      {IC(menu),"全部菜单","打开 EdgeTX 原生功能列表",MenuAll,0}};
    menuList(m,8);
  }
  void flightList(){
    top("飞行工具","FLIGHT   /   飞场常用",false);
    static const MenuItem m[]={
      {IC(signal),"遥测仪表","链路、位置、姿态与电池",Go,Telemetry},
      {IC(list),"飞前检查","六项手动检查，无解锁控制",Go,Preflight},
      {IC(stopwatch),"分段计时","本地计时与最近四个分段",Go,Timers},
      {IC(battery),"电池设置","容量、单节提示与剩余量",Go,Pack},
      {IC(tune),"通道监视器","查看摇杆和 AUX 输出",Native,QM_TOOLS_CHAN_MON},
      {IC(switches),"逻辑监视器","检查逻辑开关状态",Native,QM_TOOLS_LS_MON},
      {IC(chart),"系统统计","性能、耗时与运行状态",Native,QM_TOOLS_STATS},
      {IC(scripts),"脚本中心","启动工具与脚本设置",Go,ScriptHub}};
    menuList(m,8);
  }

  void appearance(){
    top("个性化","设置保存在遥控器存储中");
    box(20,76,760,112,panel,16);
    text(42,103,154,"主题色",19);
    text(42,141,155,colorName[prefs.color],17,primary);
    for(int i=0;i<8;i++){
      int x=201+i*70;
      box(x+9,107,46,46,accents[i],23);
      if(prefs.color==i){rim(x+3,101,58,58,white,29,2);icon(IC(ok),x+32,130,24,nearBlack);}
      hit(x,95,64,71,Choose,0,i);
    }
    text(27,228,132,"首页布局",19);
    btn(202,205,190,46,"机型视图",Choose,1,0,!prefs.layout);
    btn(405,205,190,46,"飞行仪表",Choose,1,1,prefs.layout);
    btn(608,205,165,46,"预览",Go,Home);
    text(27,292,160,"优先显示机名",19);
    btn(202,269,190,46,"飞控名称",Choose,2,1,prefs.showNames);
    btn(405,269,190,46,"模型名称",Choose,2,0,!prefs.showNames);
    text(609,291,170,prefs.showNames?"读取后短时显示":"使用本地名称",15,muted,Center);
    text(27,356,147,"坐标显示",19);
    btn(202,333,190,46,"显示经纬度",Choose,3,0,!prefs.privacy);
    btn(405,333,190,46,"隐藏经纬度",Choose,3,1,prefs.privacy);
    btn(608,333,165,46,"保存设置",Apply,0,0,true);
    navigation();
  }
  void album(){
    top("机型与展示","每个模型单独保存");
    for(int i=0;i<4;i++){
      int x=20+192*i;
      bool active=plane.body==i&&!plane.photo;
      box(x,78,184,162,active?shade():panel,16);
      if(active)rim(x,78,184,162,primary,16,2);
      img(x+4,85,minis[i]);
      text(x+6,213,172,bodyName[i],17,active?primary:white,Center);
      hit(x,78,184,162,Choose,4,i);
    }
    btn(20,254,183,46,"模型自带图片",Choose,5,1,plane.photo,g_model.header.bitmap[0]!=0);
    text(216,277,555,plane.photo?photoId:g_model.header.bitmap[0]?"PNG 或 BMP，最大 800 × 480":"在模型设置中指定图片后可选用",15,muted);
    text(23,329,100,"首页指标",17,white);
    for(int i=0;i<6;i++)btn(121+i*111,306,103,46,statNames[i],Choose,6,i,plane.stat==i);
    btn(20,367,196,49,"模型设置",Native,QM_MODEL_SETUP);
    btn(228,367,199,49,"电池设置",Go,Pack);
    btn(440,367,340,49,"保存到当前模型",Apply,1,0,true);
    text(22,448,747,"内置机图用于区分机型，实际飞控与接收机设置不随图片切换。",15,muted,Center);
  }
  void counter(int x,int y,int w,int k,const char* value,const char* name,const char* hint,int step=1){
    text(x,y+15,255,name,19);
    text(x,y+41,300,hint,15,muted);
    int r=x+w;
    btn(r-353,y+1,57,48,"-",Increment,k,-step);
    btn(r-61,y+1,57,48,"+",Increment,k,step);
    text(r-286,y+24,216,value,22,white,Center);
  }
  void powerProfile(){
    top("动力电池","本地显示设置，不修改飞控");
    counter(31,89,733,0,plane.cells?Fmt("%dS",plane.cells):Fmt("自动"),"电芯数量","自动使用本次 BF 读取的串数");
    counter(31,162,733,1,plane.capacity?Fmt("%u mAh",plane.capacity):Fmt("自动"),"标称容量","容量减消耗量，仅估算剩余比例",50);
    counter(31,235,733,2,dec(plane.warning,2," V"),"单节电压提示","低于此值时首页电压改变颜色",5);
    int packs[]={0,450,850,1100,1300,1500,1800,2200};
    for(int i=0;i<8;i++)
      btn(21+i*96,311,87,42,i?Fmt("%d",packs[i]):Fmt("自动"),Choose,7,packs[i],plane.capacity==packs[i]);
    text(23,380,750,"仅显示整包电压除以串数的平均值，不能检测单个电芯是否异常。",15,muted,Center);
    btn(20,409,228,50,"恢复自动",Reset,0);
    btn(261,409,519,50,"保存到当前模型",Apply,1,0,true);
  }
  void controlCenter(){
    top("快捷控制","音量与亮度沿用 EdgeTX 设置");
    counter(31,93,733,3,Fmt("%d%%",light*100/BACKLIGHT_LEVEL_MAX),"屏幕亮度","保留系统背光下限",5);
    meter(32,157,725,7,light,BACKLIGHT_LEVEL_MAX,primary);
    counter(31,189,733,4,Fmt("%d / %d",volume,VOLUME_LEVEL_MAX),"遥控器音量","包括提示音和语音",1);
    meter(32,253,725,7,volume,VOLUME_LEVEL_MAX,primary);
    btn(22,298,238,55,"个性化",Go,Appearance);
    btn(275,298,238,55,"飞前检查",Go,Preflight);
    btn(528,298,248,55,"保存更改",Apply,2,0,true);
  }
  void flightCheck(){
    top("飞前检查","手动核对，勾选不代表自动检测通过");
    int done=0;
    for(int i=0;i<6;i++){
      int x=20+(i%2)*386,y=88+(i/2)*76;bool ok=checklist&(1<<i);
      if(ok)done++;
      box(x,y,373,63,ok?shade():panel,14);
      rim(x+17,y+18,27,27,ok?primary:dull,8,2);
      if(ok)icon(IC(ok),x+30,y+32,18,primary);
      text(x+57,y+31,303,checks[i],17,ok?primary:white);
      hit(x,y,373,63,Check,i);
    }
    text(24,354,112,Fmt("%d  /  6",done),22,primary);
    meter(103,351,466,7,done,6,primary);
    btn(601,328,177,51,"清空勾选",Reset,1);
  }
  void watch(){
    top("分段计时","本地秒表，离开此页继续计时");
    uint32_t t=elapsed+(running?now-began:0);
    unsigned next=lastLap;
    box(21,83,404,296,panel,16);
    text(39,122,363,running?"正在计时":"秒表",19,primary,Center);
    text(33,187,381,Fmt("%s.%u",timeValue(int(t/100)).s,unsigned(t/10%10)),62,white,Center);
    text(36,247,373,Fmt("模型计时器 1     %s",timeValue(timersStates[0].val).s),17,muted,Center);
    btn(36,298,117,53,running?"暂停":"启动",TimerAct,0,0,true);
    btn(165,298,117,53,"分段",TimerAct,1,0,false,running&&t>next);
    btn(294,298,116,53,"清零",TimerAct,2,0,false,!running);
    text(453,106,305,"最近四段",19);
    for(int i=0;i<4;i++){
      int y=142+i*58;
      box(447,y,329,49,panel,11);
      text(464,y+24,123,Fmt("LAP   %02d",i+1),17,muted);
      text(553,y+24,200,i<laps?Fmt("%s.%02u",timeValue(lap[i]/100).s,lap[i]%100):Fmt("--:--"),22,white,Right);
    }
  }
  void telemetryPage(){
    auto& a=radio.air;
    top("遥测仪表",radio.online()?"CRSF 实时回传":"等待接收机回传");
    box(20,77,761,126,panel,16);
    text(37,100,295,"链路质量    /    最近 60 秒",17);
    text(575,100,179,radio.online()?Fmt("LQ  %d%%",a.lq):Fmt("无信号"),19,primary,Right);
    for(int j=0;j<=2;j++)box(37,127+j*27,720,1,edge);
    for(int i=0;i<a.count;i++){
      int val=a.timeline[i];
      if(val==255)continue;
      int x=37+(60-a.count+i)*12,y=182-val*55/100;
      if(i>0&&a.timeline[i-1]!=255)line(x-7,182-a.timeline[i-1]*55/100,x+5,y,val<80?amber:primary,2);
      else box(x+2,y-2,5,5,primary,2);
    }
    dataCell(29,231,180,"接收信号",a.rssi?Fmt("%d",a.rssi):Fmt("--"),"dBm");
    dataCell(218,231,180,"信噪比",statVal(3),"dB");
    dataCell(406,231,179,"卫星数",statVal(0),"颗");
    dataCell(596,231,179,"飞行模式",Fmt("%s",a.mode[0]?a.mode:"--"));
    dataCell(29,303,176,"地速",statVal(1),"km/h");
    dataCell(218,303,174,"GPS 高度",a.altGps!=AirStats::none?Fmt("%d",a.altGps):Fmt("--"),"m");
    dataCell(406,303,176,"地面航向",statVal(4),"°");
    dataCell(596,303,175,"爬升率",statVal(5),"m/s");
    text(27,379,751,Fmt("本次记录     最低链路 %s      最低电压 %s      峰值电流 %s      最高地速 %s",
      a.minLq>0?Fmt("%d%%",a.minLq).s:"--",a.minVolts>0?dec(a.minVolts,1," V").s:"--",
      a.maxCurrent>=0?dec(a.maxCurrent,1," A").s:"--",a.maxSpeed>=0?dec(a.maxSpeed,1," km/h").s:"--"),15,muted);
    if(!prefs.privacy&&a.sats>0&&AirStats::coordOK(a.latitude,a.longitude)){
      int lat=abs(a.latitude),lon=abs(a.longitude);
      text(24,434,421,Fmt("%d.%06d° %s    %d.%06d° %s",lat/10000000,lat%10000000/10,a.latitude<0?"S":"N",
        lon/10000000,lon%10000000/10,a.longitude<0?"W":"E"),19,white);
    }else text(24,434,400,prefs.privacy?"经纬度已隐藏":"暂无有效坐标",17,muted);
    btn(472,411,143,48,"清除记录",Reset,2);
    btn(627,411,150,48,"飞行仪表",Go,Instruments,0,true);
  }
  void about(){
    top("关于系统","TX16S MK3");
    box(21,79,758,113,panel,16);
    img(42,111,&img_emblem,brand());
    img(165,119,&img_word,white);
    text(165,157,360,"FPV RADIO     /     0.5.0 RC3",15,muted);
    text(444,118,307,simulation()?"Windows 本地模拟":"EdgeTX 原生系统",19,primary,Right);
    text(391,154,362,"MSP 1.45 – 1.49     /     CRSF",15,muted,Right);
    text(26,229,748,"基于 EdgeTX，兼容指定版本的 Betaflight。独立社区项目。",17,white);
    text(26,269,748,"基于 EdgeTX，适用 GPL v2。字体使用 Kanit 与思源黑体。",17,muted);
    text(26,309,748,"未完成实机验证。上电调试请拆桨，并保留原厂固件和模型备份。",17,amber);
    btn(22,351,362,47,"硬件与固件信息",Native,QM_RADIO_VERSION);
    btn(400,351,376,47,"标准桌面",Classic);
  }
