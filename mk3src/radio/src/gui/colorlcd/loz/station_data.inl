// SPDX-License-Identifier: GPL-2.0-or-later
// Native equivalents of the field workflows, with local capability checks.
enum Section:uint8_t {
  BOverview,BSetup,BPorts,BConfig,BPower,BPreset,BPid,BReceiver,BModes,BAdjust,BFailsafe,BServos,BGps,BMotors,BOsd,BVtx,BLed,BSensors,BBackups,BCli,BFlightPlan,BMav,BFirmware,BSupport,BCount
};
struct Category{
  const char* title;
  const char* full;
  Icon icon;
  int n;
  const char* tabs[6];
};
static const Category catalog[]={
  {"飞前状态","Preflight",IC(gauge),4,{"概览","解锁限制","板载信息","状态位"}},
  {"设置","Setup",IC(gear),4,{"基本设置","传感器","安装方向","校准"}},
  {"端口","Ports",IC(ports),3,{"串口功能","波特率","串口说明"}},
  {"配置","Configuration",IC(tune),5,{"飞控","功能开关","蜂鸣器","名称","高级"}},
  {"电源与电池","Power",IC(battery),5,{"电池","阈值","电压计","电流计","电池组"}},
  {"预设","Presets",IC(layers),3,{"本地预设","配置组","官方预设"}},
  {"PID 调校","PID Tuning",IC(chart),6,{"PID","高级","Rates","油门","滤波","简化调参"}},
  {"接收机","Receiver",IC(radio),5,{"通道","接收设置","死区","平滑","通道映射"}},
  {"模式","Modes",IC(switches),3,{"开关范围","当前模式","关联逻辑"}},
  {"调整","Adjustments",IC(tune),3,{"调整范围","通道","调整说明"}},
  {"失控保护","Failsafe",IC(shield),3,{"阶段设置","通道回退","救援参数"}},
  {"舵机","Servos",IC(layers),3,{"行程","输出","混控"}},
  {"GPS","GPS",IC(sat),4,{"定位","配置","救援","救援 PID"}},
  {"电机","Motors",IC(quad),5,{"输出","电调","配置","顺序","测试"}},
  {"OSD","OSD",IC(osd),5,{"画布","元素","告警","统计","设置"}},
  {"图传","Video Transmitter",IC(antenna),4,{"设备","频率表","功率表","状态"}},
  {"灯带","LED Strip",IC(palette),5,{"布局","灯珠","调色板","模式","配置"}},
  {"传感器","Sensors",IC(activity),4,{"波形","原始值","硬件","调试"}},
  {"备份与对比","Backups",IC(save),3,{"本地快照","对比","导出范围"}},
  {"参数中心","CLI",IC(cmd),3,{"参数查询","常用参数","参数库"}},
  {"航线","Flight Plan",IC(plane),2,{"导航状态","飞行计划"}},
  {"MAVLink","MAVLink",IC(link),2,{"端口","遥测"}},
  {"固件","Firmware",IC(chip),2,{"当前版本","固件刷写"}},
  {"诊断与帮助","Support",IC(info),3,{"链路诊断","兼容性","使用帮助"}},
};
static_assert(BCount==24,"4 banks of 6 tabs");
static constexpr Color gold=0xffbb00;
static const char* const noWire="当前无线通道不提供此操作";
static const char* const needUsb="需要通过 USB 使用官方地面站";
static const char* const seeOnly="飞控状态或传感器回传";
static const char* const risky="关系到控制链路或解锁安全，请使用 USB";
static const char* const noApi="此固件与硬件组合未提供数据";

struct Entry{
  char title[49],value[68],reason[94],unit[16];
  Param p;
  Limits range;
  uint8_t width;
  int base;
  int request,action,arg;
};
struct SectionState {
  int index=0,sub=0,turn=0,pages=1,bank=0;
  int item=0,element=1,profile=0,curve=0;
  int detail=-1;
  int number=0;
  Entry list[122]{};
  int rowCount=0;
  bool clipped=false;
  Entry selected{};
  char input[41]{};
  char cliDetail[2041]{};
  int inputKey=0,keys=0;
  uint32_t guardTime=0;
  bool acknowledged=false;
  uint8_t request[44]{};
  int size=0;
  int help=0;
};
static const char* apiMessage(const Block& a){
  switch(a.state){
    case Block::Expired:return "请求超时";
    case Block::Broken:return "回包损坏";
    case Block::Partial:return "数据不完整";
    case Block::Refused:return "固件未提供";
    default:return "暂无数据";
  }
}
static const char* sensorName(int i){
  static const char* const s[]={"加速度计","气压计","磁力计","GPS","测距仪","陀螺仪","光流","空速管"};
  return i>=0&&i<8?s[i]:"未知传感器";
}
static const char* motorProtocol(int i){
  static const char* const names[]={"PWM","ONESHOT125","ONESHOT42","MULTISHOT","BRUSHED","DSHOT150","DSHOT300","DSHOT600"};
  return i>=0&&i<8?names[i]:"未识别或未启用";
}
static const char* flagName(int i,int api){
  static const char* const s[]={"无陀螺仪","失控保护","接收机失联","开关未复位","失控保护开关",
    "起飞失控","撞击保护","油门过高","倾角超限","上电等待","未预解锁","CPU 负载过高",
    "校准中","CLI 活动","OSD 菜单活动","BST 占用","MSP 禁止解锁","锁机模式",
    "GPS 未定位","GPS 救援","DShot 回传异常","需要重启","DShot 位操作","加速度未校准",
    "电机协议","反乌龟模式","定高模式","定点模式","自动驾驶","解锁开关"};
  if(i==(api<47?25:api==47?28:29))return "解锁开关";
  if(api==45&&i==3)return "接收机恢复异常";
  if(api==45&&i==20)return "RPM 滤波";
  return i>=0&&i<30?s[i]:"未识别标志";
}
static Fmt portName(int n){
  if(n<=9)return Fmt("UART%d",n+1);
  if(n>=50&&n<=65)return Fmt("UART%d",n-50);
  if(n>=70&&n<=79)return Fmt("PIO UART%d",n-70);
  if(n==40)return Fmt("LPUART1");
  if(n==20)return Fmt("USB VCP");
  if(n==30||n==31)return Fmt("SOFT %d",n-29);
  return Fmt("ID %d",n);
}
static Fmt portFlags(uint32_t bits,int api){
  if(api>=49&&!bits)return Fmt("固件未提供");
  if(!bits)return Fmt("未分配");
  const char* names[]={"MSP","GPS","FrSky","HoTT","LTM","S.Port","串行 RX",nullptr,nullptr,
    "MAVLink","ESC","SmartAudio","iBus","Tramp","RC Device","LIDAR","OSD","VTX MSP","云台","LiDAR NL","OSD TEXT"};
  Fmt out("");
  for(int i=0;i<21;i++){
    if(!(bits&(1ul<<i))||!names[i])continue;
    size_t n=strlen(out.s);
    if(n+strlen(names[i])+4>sizeof(out.s))break;
    if(n)strcat(out.s," + ");
    strcat(out.s,names[i]);
  }
  if(!*out.s)return Fmt("其他功能");
  return out;
}
static const char* baud(int n){
  static const char* const speeds[]={"AUTO","9600","19200","38400","57600","115200","230400","250000",
     "400000","460800","500000","921600","1M","1.5M","2M","2.47M"};
  return n>=0&&n<int(sizeof(speeds)/sizeof(*speeds))?speeds[n]:"--";
}
static const char* rcLabel(int n){
  static const char* const names[]={"Roll","Pitch","Yaw","Throttle","AUX 1","AUX 2","AUX 3","AUX 4","AUX 5","AUX 6",
     "AUX 7","AUX 8","AUX 9","AUX 10","AUX 11","AUX 12","AUX 13","AUX 14"};
  return n>=0&&n<18?names[n]:"CH";
}
static const char* axisTitle(int i){return i==0?"ROLL":i==1?"PITCH":"YAW";}
static const char* modeTitle(int id){
  switch(id){
    case 0:return "ARM";case 1:return "ANGLE";case 2:return "HORIZON";case 3:return "ALT HOLD";
    case 4:return "ANTI GRAVITY";case 5:return "MAG";case 6:return "HEADFREE";case 7:return "HEADADJ";case 8:return "CAMSTAB";
    case 11:return "POS HOLD";case 13:return "BEEPER";case 15:return "LEDLOW";
    case 19:return "OSD DISABLE";case 20:return "TELEMETRY";case 27:return "FAILSAFE";
    case 28:return "AIR MODE";case 29:return "3D";case 30:return "FPV ANGLE MIX";
    case 32:return "CAMERA 1";case 33:return "CAMERA 2";case 34:return "CAMERA 3";
    case 35:return "FLIP OVER";case 36:return "PREARM";case 37:return "BEEP GPS";
    case 39:return "VTX PIT MODE";case 40:return "USER 1";case 41:return "USER 2";case 42:return "USER 3";
    case 43:return "USER 4";case 44:return "PID AUDIO";case 45:return "PARALYZE";
    case 46:return "GPS RESCUE";case 47:return "ACRO TRAINER";case 48:return "VTX DISABLE";
    case 49:return "LAUNCH CONTROL";case 50:return "MSP OVERRIDE";case 51:return "STICK CMD";
    case 52:return "BEEPER MUTE";case 53:return "READY";case 54:return "LAP RESET";
    case 55:return "CHIRP";case 56:return "AUTOPILOT";case 57:return "WP CAPTURE";case 58:return "LAUNCH";
    default:return "MODE";
  }
}
static bool skipMode(int id){return id==26||id==31;}
static Fmt modeName(const Block& names,const Block& ids,int index){
  int pos=0;
  for(int k=0;k<=index&&pos<names.n;k++){
    int last=pos;
    while(pos<names.n&&names.p[pos]!=';')pos++;
    if(k==index&&pos>last)return keyText(names,last,pos-last);
    pos++;
  }
  return Fmt("%s",modeTitle(ids.b(index)));
}
static bool getBoard(const Block& b,char* a,char* name,char* vendor,int& extra){
  if(!b.has(0,8))return false;
  int next=8;char* targets[]={a,name,vendor};
  for(auto dest:targets){
    if(!b.has(next))return false;
    int n=b.b(next++);
    if(n&& !b.has(next,n))return false;
    b.str(dest,32,next,n);next+=n;
  }
  extra=next+32;
  return b.has(extra,4);
}
static const char* const osdItems[]={
"RSSI","总电压","准星","人工地平线","地平线侧栏","计时器 1","计时器 2","飞行模式","飞控名称","油门位置","图传频道","电流","消耗电量","GPS 速度","卫星数","高度","横滚 PID","俯仰 PID","偏航 PID","功率","PID 与 Rate 组","警告","平均单节电压","经度","纬度","调试值","俯仰角","横滚角","电池余量","锁定标志","返航方向","返航距离","航向","垂直速度","罗盘","电调温度","电机转速","预计剩余时间","日期时间","调整范围","核心温度","反重力","过载","电机诊断","","反乌龟指示","链路质量","飞行距离","左摇杆","右摇杆","飞手名称","电机转速频率","Rate 组名","PID 组名","配置组名称","RSSI dBm","接收通道","相机边框","效率","总架次","上下参考","遥控功率","消耗电能","辅助通道","就绪模式","信噪比","眼镜电压","图传电压","码率","延迟","系统距离","系统链路","眼镜录像","图传录像","系统警告","图传温度","风扇转速","本圈用时","上圈用时","最佳三圈","调试值 2","自定义信息 1","自定义信息 2","自定义信息 3","自定义信息 4","测距仪","串口文字","电池组名称","航点编号","航点纬度","航点经度","航点高度","航点距离","航点方向","下一航点","预计到达","导航地图","定点就绪","空速"
};
static const char* const osdStats[]={
"时间","计时器 1","计时器 2","最高速度","最大距离","最低电压","结束电压","电池电压","最低 RSSI","峰值电流","消耗容量","最高高度","","","最大过载","电调最高温度","最高转速","最低链路质量","飞行距离","FFT 峰值","总架次","总时长","总里程","最低 RSSI dBm","消耗电能","最低信噪比","最佳连续三圈","单圈最佳","满油门时间","满油门次数","平均油门"
};
