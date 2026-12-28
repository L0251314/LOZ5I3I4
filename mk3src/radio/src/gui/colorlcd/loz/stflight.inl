// SPDX-License-Identifier: GPL-2.0-or-later
  static Fmt coord(int32_t pos,bool lat){
    int32_t n=pos<0?-pos:pos;
    return Fmt("%ld.%06ld° %c",(long)(n/10000000),(long)(n%10000000/10),lat?(pos<0?'S':'N'):(pos<0?'W':'E'));
  }
  void gpsPage(){
    int s=st.sub;auto& g=bf.b[106];auto& h=bf.b[107];
    if(st.index==BFlightPlan&&s==1){
      row("管理航点","需 MAVLink","当前使用的是接收机的 MSP 通道");
      row("航线导入与上传","需独立数传",needUsb);
      row("任务启动","无线入口已禁止",risky);
      actionRow("检查 MAVLink 端口","查看",JumpSection,BMav*10);
      return;
    }
    if(!s){
      if(!g.has(0,18)){requestRow("GPS 数据",106);return;}
      int32_t lat=g.d(2),lon=g.d(6);
      bool fixed=g.b(0)!=0&&g.b(1)>0&&AirStats::coordOK(lat,lon);
      row("GPS 定位",Fmt("%s    /    %d 颗",fixed?"已定位":"未定位",g.b(1)),seeOnly,106);
      if(fixed){
        row("纬度",prefs.privacy?Fmt("已隐藏"):coord(lat,true),seeOnly,106);
        row("经度",prefs.privacy?Fmt("已隐藏"):coord(lon,false),seeOnly,106);
        vrow("海拔",106,10,2," m");vrow("地速",106,12,2," m/s",seeOnly,2);
        vrow("地面航向",106,14,2,"°",seeOnly,1);
        if(h.n>=5){
          vrow("距起飞点",107,0,2," m");
          vrow("返航方向",107,2,2,"°",seeOnly,0,true);
        }
        if(bf.b[109].n>=6){
          vrow("估计高度",109,0,4," m",seeOnly,2,true);
          vrow("垂直速度",109,4,2," m/s",seeOnly,2,true);
        }
      }else row("定位前不显示位置","等待定位",seeOnly,106);
      vrow(bf.api>=49?"PDOP":"精度因子",106,16,2,"",seeOnly,2);
      if(bf.api>=49){vrow("HDOP",106,18,2,"",seeOnly,2);vrow("VDOP",106,20,2,"",seeOnly,2);vrow("可见卫星",106,22);}
    }else if(s==1){
      auto& a=bf.b[132];
      if(!a.has(0,6)){requestRow("GPS 配置",132);return;}
      field("GPS 协议",132,0);field("SBAS 模式",132,1);
      field("自动配置",132,2);field("自动波特率",132,3);
      field("只设置一次起飞点",132,4);field("Galileo",132,5);
      if(bf.api>=46)field("磁偏角",133,0,2);
      actionRow("串口分配","查看 GPS 端口",JumpSection,BPorts*10);
    }else if(s==2)rescue();
    else{
      for(int i=0;i<6;i++){
        const char* label=i<3?(bf.api>=47?"高度":"油门"):(bf.api>=48?"位置":"速度");
        vrow(Fmt("救援%s   /   %c",label,"PID"[i%3]),136,i*2,2,"",risky);
      }
      if(bf.api<49)vrow("救援偏航   /   P",136,12,2,"",risky);
    }
  }
  void motors(){
    auto& mot=bf.b[104];auto& cfg=bf.b[131];auto& a=bf.b[139];auto& map=bf.b[Reorder];
    int n=bound(cfg.b(6),0,8);
    switch(st.sub){
      case 0:{
        if(!mot.n||!n){requestRow("电机输出",mot.n?131:104);break;}
        for(int i=0;i<n;i++){
          int v=mot.w(2*i);int rpm=a.has(i*13+1,4)?int(a.d(i*13+1)):-1;
          if(!mot.has(2*i,2)){requestRow("输出数据",104);break;}
          row(Fmt("电机 %d",i+1),rpm>0?Fmt("%d    /   %d rpm",v,rpm):Fmt("%d",v),risky,104);
        }
        row("电机测试","需 USB",risky);
        break;
      }
      case 1:{
        if(a.n<14||a.n!=1+13*a.b(0)||!a.b(0)){
          auto& legacy=bf.b[134];
          if(legacy.n>=4&&legacy.n==1+3*legacy.b(0)){
            for(int i=0;i<legacy.b(0)&&i<8;i++){
              vrow(Fmt("ESC %d   /   温度",i+1),134,1+i*3,1," °C");
              vrow(Fmt("ESC %d   /   转速原值",i+1),134,2+i*3,2,"","旧版电调返回原始转速，单位依设备而定");
            }
          }else{requestRow("电调遥测",139);requestRow("电调传感器",134);}
          break;
        }
        for(int i=0;i<a.b(0)&&i<8;i++){
          int j=1+i*13;
          row(Fmt("ESC %d   /   转速",i+1),Fmt("%lu rpm",(unsigned long)a.d(j)),seeOnly,139);
          vrow(Fmt("ESC %d   /   无效包",i+1),139,j+4,2,"%",seeOnly,2);
          if(a.b(j+6))vrow(Fmt("ESC %d   /   温度",i+1),139,j+6,1," °C");
          if(a.w(j+7)||a.w(j+9)){
            vrow(Fmt("ESC %d   /   电压",i+1),139,j+7,2," V",seeOnly,2);
            vrow(Fmt("ESC %d   /   电流",i+1),139,j+9,2," A",seeOnly,2);
            vrow(Fmt("ESC %d   /   消耗",i+1),139,j+11,2," mAh");
          }
        }
        break;
      }
      case 2:{
        if(bf.b[90].has(3))row("电机协议",motorProtocol(bf.b[90].b(3)),risky,90);
        vrow("电机数量",131,6);field("磁极数",131,7);
        vrow("双向 DShot",131,8,1,"",risky);vrow("电调传感器",131,9,1,"",risky);
        if(bf.api>=49)field("电机 KV",131,10,2," KV");
        vrow("电机空转",90,6,2,"%",risky,2);
        if(bf.api<47)vrow("最低油门",131,0,2," us",risky);
        vrow("最高油门",131,2,2," us",risky);vrow("最小指令",131,4,2," us",risky);
        vrow("PWM 频率",90,4,2," Hz",risky);
        break;
      }
      case 3:
        if(map.n<2||map.n!=1+map.b(0)){requestRow("电机顺序",Reorder);break;}
        for(int i=0;i<map.b(0)&&i<8&&(!n||i<n);i++)
          row(Fmt("电机 %d",i+1),Fmt("输出 %d",map.b(i+1)+1),risky,Reorder);
        row("重新排序","需 USB",risky);break;
      default:
        row("电机直接控制","已禁止",risky);
        row("电机转向向导","需 USB",risky);
        row("DShot 命令","已禁止",risky);
        row("电调直通","需 USB",risky);
        actionRow("电调遥测","只读",JumpSection,BMotors*10+1);
    }
  }
  void sensorGraph(){
    static const char* const title[]={"加速度","陀螺仪","磁力计"};
    static constexpr Color axes[]={0xff806b,green,blue};
    for(int i=0;i<3;i++)btn(192+i*201,124,191,40,title[i],BfChoice,3,i,i==traceAxis);
    box(190,174,596,187,panel,14);
    int peak=10;
    for(auto& serie:plot)for(int j=0;j<plotCount;j++)if(abs(int(serie[j]))>peak)peak=abs(int(serie[j]));
    for(int j=0;j<5;j++)box(245,189+38*j,519,1,j==2?dull:edge);
    for(int j=0;j<11;j++)box(245+51*j,189,1,153,edge);
    text(196,189,45,Fmt("%d",peak),13,dull,Right);text(196,265,45,"0",13,dull,Right);
    text(196,338,45,Fmt("-%d",peak),13,dull,Right);
    for(int i=0;i<3;i++){
      for(int j=1;j<plotCount;j++){
        int x=245+(52-plotCount+j)*10;
        line(x-10,265-plot[i][j-1]*73/peak,x,265-plot[i][j]*73/peak,axes[i],2);
      }
      text(199+i*139,390,126,plotCount?Fmt("%c   %d","XYZ"[i],plot[i][plotCount-1]):Fmt("%c   --","XYZ"[i]),17,axes[i]);
    }
    text(617,390,161,"原始值  /  低频",15,dull,Right);
    if(plotCount<2)text(253,242,491,"开启连续读取，显示近期采样",17,muted,Center);
  }
  void sensorPage(){
    if(st.sub==1){
      const char* labels[]={"加速度","陀螺仪","磁力计"};
      for(int i=0;i<9;i++)vrow(Fmt("%s   /   %c",labels[i/3],"XYZ"[i%3]),102,i*2,2,"",seeOnly,0,true);
      vrow("横滚",108,0,2,"°",seeOnly,1,true);vrow("俯仰",108,2,2,"°",seeOnly,1,true);
      vrow("航向",108,4,2,"°",seeOnly,0,true);
    }else if(st.sub==2)listHardware();
    else{
      vrow("调试模式",90,18);
      auto& d=bf.b[254];
      for(int j=0;j<d.n/2&&j<8;j++)vrow(Fmt("DEBUG %d",j),254,2*j,2,"",seeOnly,0,true);
      if(!d.n)requestRow("调试数据",254);
      row("常规数据记录","需 USB","本机只显示短时波形，不做日志存储");
    }
  }
