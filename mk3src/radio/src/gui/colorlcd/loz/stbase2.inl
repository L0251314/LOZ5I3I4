
  void powerPage(){
    int s=st.sub;auto& a=bf.b[130];auto& p=bf.b[32];
    if(!s){
      if(!a.has(0,11)){requestRow("电池状态",130);return;}
      int n=a.b(0),v=a.w(9);
      row("动力电池",n?Fmt("%dS  /  %s V",n,dec(v,2).s):Fmt("飞控未检测到"),seeOnly,130);
      row("平均单节电压",n?dec((v+n/2)/n,2," V"):Fmt("--"),seeOnly,130);
      vrow("实时电流",130,6,2," A",seeOnly,2,true);
      vrow("本次消耗",130,4,2," mAh");
      vrow("飞控标称容量",130,1,2," mAh");
      const char* names[]={"正常","低电压警告","电压过低","未接入","初始化中"};
      row("电池状态",a.b(8)<5?names[a.b(8)]:"未知",seeOnly,130);
      if(n&&v)row("瞬时功率",dec((v*a.s(6))/1000,1," W"),"以飞控电压和电流计算",130);
    }else if(s==1){
      field("标称容量",32,3,2," mAh");
      field("最低单节电压",32,7,2);
      field("最高单节电压",32,9,2);
      field("低电压警告",32,11,2);
      if(p.n==13){
        static const char* v[]={"关闭","ADC","ESC","MSP"};
        static const char* c[]={"关闭","ADC","虚拟","ESC","MSP"};
        row("电压计来源",p.b(5)<4?v[p.b(5)]:"未知",risky,32);
        row("电流计来源",p.b(6)<5?c[p.b(6)]:"未知",risky,32);
      }
    }else if(s==2||s==3){
      bool volts=s==2;
      int k=volts?56:40;
      auto& b=bf.b[k];auto& m=bf.b[volts?128:129];
      if(!b.n)requestRow(volts?"电压计配置":"电流计配置",k);
      int j=1;
      for(int i=0;i<b.b(0)&&b.has(j);i++){
        int size=b.b(j++);
        if(!b.has(j,size)||size<(volts?5:6)){requestRow("表计格式",k);break;}
        row(Fmt("表计 %d   /   类型",b.b(j)),Fmt("ID %d",b.b(j+1)),seeOnly,k);
        if(volts){
          field("电压比例",k,j+2);
          field("分压系数",k,j+3);
          field("分压倍率",k,j+4);
        }else{
          field("电流比例",k,j+2,2);field("零点偏移",k,j+4,2);
        }
        j+=size;
      }
      int size=volts?2:5;
      for(int i=0;m.has(i,size)&&i<size*20;i+=size){
        if(volts)row(Fmt("电压计 %d",m.b(i)),dec(m.b(i+1),1," V"),seeOnly,128);
        else row(Fmt("电流计 %d",m.b(i)),Fmt("%d mAh   /   %d mA",m.w(i+1),m.w(i+3)),seeOnly,129);
      }
    }else{
      auto& b=bf.b[PowerProfile];
      if(b.n!=13){requestRow("电池配置组",PowerProfile,"电池组接口需要 API 1.48 或更新版本");return;}
      row("当前电池组",Fmt("%d / %d",b.b(0)+1,bf.status.powerCount),seeOnly,PowerProfile);
      field("最低电压",PowerProfile,1,2);
      field("最高电压",PowerProfile,3,2);
      field("警告电压",PowerProfile,5,2);
      field("满电电压",PowerProfile,7,2);
      field("额定容量",PowerProfile,9,2," mAh");
      vrow("强制电芯数",PowerProfile,11,1,"",risky);field("消耗提示",PowerProfile,12,1,"%");
      actionRow("修改电压与容量","当前配置组",JumpSection,BPower*10+1);
    }
  }
  void profiles(){
    if(!st.sub){
      actionRow("采集本机参考","读取当前飞控配置",GetBundle);
      actionRow("手动调参","PID、Rates 与滤波",OpenPreset);
      actionRow("对比已保存的参数","读取与对比",CompareSnapshot);
      row("整套无线套用","只支持逐项核对","飞控目标和硬件不同，不能直接套用",140);
      row("在线预设库","需官方应用",needUsb);
    }else if(st.sub==1){
      profileRow(0);
      nameField("PID 组名",PidTitle);
      profileRow(1);
      nameField("Rate 组名",RateTitle);
      if(bf.api>=48)profileRow(2);
      row("复制配置组","需 USB",risky);
      row("重置当前配置组","需 USB",risky);
    }else{
      row("官方在线预设","需官方应用","预设包含脚本、依赖和多组参数");
      row("导入外部命令","需 USB",needUsb);
      actionRow("查看当前配置组","读取配置",JumpSection,BPreset*10+1);
      actionRow("保存本机配置参考","本地快照",GetBundle);
    }
  }
