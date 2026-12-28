// SPDX-License-Identifier: GPL-2.0-or-later
  enum JobId {NoJob=0,EditName,JumpSection,OpenOSD,OpenLED,OpenMode,OpenAdjustment,
    ShowRates,OpenCLI,GetCLI,MakeSnapshot,CompareSnapshot,OpenPreset,OpenVtx,GetBundle,
    ShowDetails,SelectAxis,ShowMotors,OpenPalette,OpenPort,EditSetting,OpenSettingGroup,CatalogSetting,EditFilterPair};
  static bool editing(int job){return !job||job==EditName||job==OpenMode||job==OpenPort||job==EditSetting||job==OpenAdjustment||job==EditFilterPair;}
  template<size_t N> static void assign(char (&out)[N],const char* s){
    if(!s){out[0]=0;return;}
    size_t n=strlen(s);
    if(n>=N){n=N-1;while(n&&(s[n]&0xc0)==0x80)n--;}
    memcpy(out,s,n);out[n]=0;
  }
  Entry& row(const char* title,const char* value,const char* reason=seeOnly,int k=0){
    if(st.rowCount>=122){st.clipped=true;st.rowCount=121;}
    Entry& a=st.list[st.rowCount++];
    a.p=Param();a.range=Limits();a.width=0;a.base=0;
    a.request=k;a.action=a.arg=0;a.unit[0]=0;
    assign(a.title,title);assign(a.value,value);assign(a.reason,reason);
    return a;
  }
  void actionRow(const char* title,const char* textValue,int job,int arg=0,int key=0){
    auto& a=row(title,textValue,"",key);a.action=job;a.arg=arg;
  }
  void requestRow(const char* title,int key,const char* detail=noApi){
    auto& a=bf.b[key];
    row(title,bf.busy()&&a.state==Block::Empty?"读取中":apiMessage(a),detail,key);
  }
  void vrow(const char* title,int key,int off,int width=1,const char* unit="",const char* why=seeOnly,int scale=0,bool sign=false){
    auto& a=bf.b[key];
    if(!a.has(off,width)){requestRow(title,key);return;}
    int v=a.val(off,width);if(sign){if(width==2)v=int16_t(v);if(width==1)v=int8_t(v);}
    row(title,scale?dec(v,scale,unit):Fmt("%d%s",v,unit),why,key);
  }
  const char* reasonFor(const Entry& e)const{
    if(!editing(e.action))return "";
    if(!e.range.width&&!e.action)return e.reason;
    if(e.request==150&&e.p.key==150&&bf.dirty)return "先核对并保存修改，再切换配置组";
    if(e.request==PowerProfile&&bf.b[PowerProfile].b(0)!=bf.status.power)return "电池配置组已切换，请重新读取";
    if(bf.uncertain)return "上次写入结果不确定，需先核对";
    if(!bf.known)return "未取得有效飞控 UID";
    if(bf.status.armed)return "飞控已解锁";
    if(!strcmp(radio.air.mode,"!FS!"))return "飞控报告失控保护";
    if(bf.status.reboot)return "飞控要求重新启动";
    if(!bf.status.valid)return "飞控状态不可用";
    if(!radio.air.linked(now)||radio.air.lq<90||now-radio.air.linkTime>50)return "链路质量不足或回传已过期";
    if(bf.busy())return "等待读取完成";
    if(!bf.writable())return "请先重新确认飞控连接";
    if((e.request==PowerProfile&&bf.pendingKey(32))||(e.request==32&&bf.pendingKey(PowerProfile)))
      return "请先保存电池修改，再切换电池页面";
    if(bf.mixedEdit(e.request))return "请先保存当前修改，再切换写入方式";
    if(bf.dirty>=12&&!bf.pendingKey(e.request))return "请先核对和保存现有修改";
    return "";
  }
  Fmt display(const Entry& a,int v)const{
    int k=a.p.key,o=a.p.off,t=a.p.part;
    if(k==CustomGet)return namedValue(v);
    if(k==88&&o==3){
      if(v>=1&&v<=8&&bf.b[Power1+v-1].n>=4)return Fmt("%d   /   %s",v,keyText(bf.b[Power1+v-1],4).s);
      return Fmt("档位 %d",v);
    }
    if(k==88&&o==8)return Fmt("%s",v==0?"关闭":v==1?"开启":v==2?"首次解锁前":"未知");
    if(k==88&&(o==1||o==2)){
      int band=o==1?v:bf.b[88].b(1),channel=o==2?v:bf.b[88].b(2);
      int f=tableFrequency(bf.b,band,channel);
      return f?Fmt("B%d CH%d   %d MHz",band,channel,f):Fmt("B%d CH%d   无频点",band,channel);
    }
    if((k==32&&o>=7)||(k==PowerProfile&&o>=1&&o<=7))return dec(v,2," V");
    if(k==133||k==240)return dec(v,1,"°");
    if(k==44&&o==31)return Fmt("%s",v?"开启":"关闭");
    if(k==44&&(o==25||o==26)&&!v)return Fmt("AUTO");
    if(k==127)return Fmt("C %02d",v);
    if(k==132){
      if(o==0){const char* p[]={"NMEA","UBLOX","MSP"};return Fmt("%s",v>=0&&v<3?p[v]:"--");}
      if(o==1){const char* p[]={"AUTO","EGNOS","WAAS","MSAS","GAGAN","NONE"};return Fmt("%s",v>=0&&v<6?p[v]:"--");}
      return Fmt("%s",v?"开启":"关闭");
    }
    if(k==84&&t>=32)return Fmt("%s",v?"开启":"关闭");
    if(k==34||k==52){
      int pos=o%(k==34?4:numAdjustmentBytes(bf.api));
      if(pos==1||pos==5)return Fmt("AUX %d",v+1);
      if(pos==2||pos==3)return Fmt("%d us",900+25*v);
    }
    if(k==84&&t==7)return Fmt("X %d     /     Y %d",v&63,v>>6);
    if(k==84&&t==8&&o==2)return Fmt("%s",v==0?"英制":v==1?"公制":v==2?"英国单位":"未知");
    if(k==84&&t==9){
      const char* const src[]={"通电","累计解锁","上次解锁","通电或解锁","弹射起飞"};
      if(v>=0&&v<5)return Fmt("%s",src[v]);
    }
    if(k==84&&t==10&&v>=0&&v<3)return Fmt("%s",v==0?"1 s":v==1?"0.01 s":"0.1 s");
    if((k==36)||(k==84&&t>=3&&t<=6))return Fmt("%s",v?"开启":"关闭");
    if(k==184&&t)return Fmt("%s",v?"静音":"鸣响");
    if(k==111){
      if(o==22){const char* names[]={"Betaflight","Raceflight","KISS","Actual","Quick"};if(v>=0&&v<5)return Fmt("%s",names[v]);}
      if(o==14){const char* names[]={"关闭","比例","截断"};if(v>=0&&v<=2)return Fmt("%s",names[v]);}
      if(o<=4||(o>=10&&o<=13)){
        int rt=bf.b[111].b(22);
        bool expo=o==1||o==10||o==13;
        bool rc=o==0||o==11||o==12;
        if(expo)return dec(v,2);
        if(rt==3)return Fmt("%d °/s",v*10);
        if(rt==4)return Fmt("%d °/s",v*(rc?2:10));
        if(rt==1)return rc?Fmt("%d °/s",v*10):Fmt("%d%%",v);
        return dec(v,2);
      }
    }
    if(k==92&&(o==17||o==24||o==25||o==28)&&v>=0&&v<=3){
      const char* type[]={"PT1","BIQUAD","PT2","PT3"};
      return Fmt("%s",type[v]);
    }
    if(k==94){
      if(o==49)return Fmt("%d RPM",v*100);
      if(o==57&&v==2)return Fmt("PDS");
      if(o==25||o==28||o==57){
        if(o==25)return Fmt("%s",v?"开启":"关闭");
        if(o==28)return Fmt("%s",v?"SETPOINT":"GYRO");
        return Fmt("%s",v?"D":"PD");
      }
      if(o==27&&v<=4){const char* m[]={"OFF","RP","RPY","RP INC","RPY INC"};return Fmt("%s",m[v]);}
    }
    return Fmt("%d%s",v,a.unit);
  }
  void field(const char* title,int key,int off,int width=1,const char* unit="",int part=0,const char* why="选项不适用或当前格式只读"){
    auto& a=bf.b[key];
    if(!a.has(off,width)){requestRow(title,key);return;}
    auto& e=row(title,"",why,key);
    e.p=Param(key,off,part);e.width=width;
    e.base=paramValue(a,e.p,width,bf.api);
    e.range=limits(e.p,bf.api,a,bf.b);
    if(e.range.width!=width||!e.range.ok(e.base))e.range=Limits();
    if(key==94&&off>=39&&off<=41&&!e.range.width){
      assign(e.reason,bf.b[112].n!=15?"需读取同一配置组的 D 项与上下限":
        bf.api<47?"D Min 不能超过同轴 D 上限，请先核对 D 上限":"D 项与当前限制不符");
    }
    if(key==92&&width==2&&FilterPair::find(off)>=0){
      FilterPair pair;
      if(pair.load(bf.api,a,off))e.action=EditFilterPair;
      else {e.range=Limits();assign(e.reason,"需完整滤波数据且飞控支持本功能");}
    }
    assign(e.unit,unit);assign(e.value,display(e,e.base));
  }
  void nameField(const char* title,int key){
    auto& a=bf.b[key];
    if(!goodRead(key,a)){requestRow(title,key);return;}
    actionRow(title,a.b(1)?keyText(a,2):Fmt("未命名"),EditName,key,key);
  }
  void listRows(){
    if(!st.rowCount)row("此项没有可显示的数据",bf.busy()?"读取中":"固件未提供",noApi);
    st.pages=(st.rowCount+5)/6;
    st.turn=bound(st.turn,0,st.pages-1);
    for(int i=0;i<6;i++){
      int index=st.turn*6+i;if(index>=st.rowCount)break;
      auto& a=st.list[index];
      int y=123+i*49;
      bool readonly=*reasonFor(a);
      bool change=!readonly&&editing(a.action);
      box(190,y,596,46,panel,9);
      bool indexed=st.index==BCli&&(!a.action||a.action==EditFilterPair)&&a.request&&a.request!=CustomGet&&!metaQuery(a.request);
      bool wide=a.action==CatalogSetting||indexed;
      text(206,y+23,indexed?330:wide?413:251,a.title,wide?15:17,white);
      text(indexed?538:a.action==CatalogSetting?620:458,y+23,indexed?152:a.action==CatalogSetting?70:232,
           a.value,17,readonly?muted:change?primary:white,Right);
      if(readonly){
        text(701,y+23,75,"只读",15,dull,Center);
      }else{
        if(change)text(692,y+23,55,"修改",15,primary,Right);
        icon(change?IC(edit):IC(next),766,y+23,18,change?primary:muted);
      }
      hit(190,y,596,46,BfEntry,index);
    }
  }
  void detail(){
    top(st.selected.title,"只读   /   不能修改");
    auto& e=st.selected;
    box(21,89,758,208,panel,18);
    icon(IC(lock),65,134,24,muted);
    text(89,133,638,e.reason,19,muted);
    text(45,205,703,e.value,tw(e.value,22)>696?17:22);
    if(e.request){
      int code=readCode(e.request,bf.api);
      auto& a=bf.b[e.request];
      text(45,266,686,a.n?Fmt("MSP  0x%04X      %d B      %lu s 前",code,a.n,(unsigned long)((now-a.stamp)/100)):Fmt("MSP  0x%04X     %s",code,apiMessage(a)),15,dull);
    }
    text(26,338,749,"只读项不会发送参数修改。需要 USB 的操作请在电脑上完成。",17,muted,Center);
    btn(23,386,360,58,"返回列表",Back);
    btn(402,386,374,58,"重新读取本页",BfRefresh,0,0,true);
  }
  void picked(int index){
    if(index<0||index>=st.rowCount)return;
    auto& e=st.list[index];
    auto reason=reasonFor(e);
    if(bf.busy()&&(editing(e.action)||e.action==MakeSnapshot)){
      notify("本页仍在读取，请稍候");return;
    }
    st.selected=e;live=false;
    if(*reason){
      assign(st.selected.reason,reason);enter(StationInfo);return;
    }
    if(e.action==EditName){startText(e.arg);return;}
    if(e.action){execute(e.action,e.arg);return;}
    if(!e.range.width)return;
    st.number=e.base;st.inputKey=0;
    if(st.index==BBackups){assign(st.selected.value,display(e,e.base));if(e.range.ok(e.arg))st.number=e.arg;}
    enter(StationEdit);
  }
  void adjustPage(){
    auto& e=st.selected;
    if(e.p.key==150){profilePicker();return;}
    if(e.p.key==84&&e.p.part==7){osdPlace();return;}
    auto min=e.range.lo,max=e.range.hi;int v=st.number;
    top("手动修改",catalog[st.index].title);
    box(20,80,760,171,panel,17);
    text(44,110,525,e.title,22);
    text(522,111,230,Fmt("MSP  %d   /   %d B",readCode(e.request,bf.api),e.width),15,muted,Right);
    text(39,183,285,e.value,22,muted,Center);
    icon(IC(arrow),357,181,24,dull);
    text(397,183,354,display(e,v),22,primary,Center);
    meter(46,228,711,5,v-min,max-min,primary);
    int delta[]={-100,-10,-1,1,10,100};
    for(int i=0;i<6;i++){
      int d=delta[i];bool valid=d>0?v<max:v>min;
      if(abs(d)>max-min)valid=false;
      btn(22+128*i,270,117,53,Fmt("%+d",d),BfDelta,d,0,false,valid);
    }
    text(23,356,canInput()?559:754,Fmt("原始值   %d     /     允许范围   %d  –  %d",e.base,min,max),17,muted,Center);
    if(canInput())btn(592,333,186,47,"输入数值",BfNumber,InputShow);
    btn(22,399,223,56,"取消",Back);
    btn(256,399,205,56,"恢复原值",BfDelta,0);
    btn(472,399,306,56,"核对修改",BfConfirm,0,0,true,v!=e.base&&bf.writable());
  }
  void confirm(bool save){
    auto& e=st.selected;
    top(save?"确认保存到飞控":"确认临时修改",simulation()?"本地模拟，无射频发送":"仅在地面操作");
    if(bf.writing){
      box(20,92,760,266,panel,17);
      icon(IC(shield),400,144,30,amber);
      text(43,201,713,bf.sent()?"等待飞控确认与回读":"核对身份、油门、锁定状态与原值",22,white,Center);
      text(43,247,713,"保持供电和无线连接，结果不明时请用 USB 核对。",17,muted,Center);
      meter(87,303,627,7,bf.done()+1,bf.total()+1,primary);
      btn(244,388,312,55,"停止后续请求",BfCancel);
      return;
    }
    box(20,77,760,146,panel,15);
    if(save){
      text(45,111,710,Fmt("待保存的配置块    %d",bf.dirty),19);
      Fmt list("");
      for(int i=0;i<bf.dirty;i++){
        size_t n=strlen(list.s);snprintf(list.s+n,sizeof(list.s)-n,"%s%u",i?"  /  ":"MSP   ",unsigned(readCode(bf.dirtyKey(i),bf.api)));
      }
      if(bf.dirtyKey(0)==150){
        list=Fmt("PID %d    /    Rates %d    /    电池 %d     ·     共 %d 项",bf.status.pid+1,bf.status.rate+1,bf.status.power+1,bf.dirty);
      }
      if(bf.dirtyKey(0)==CustomGet){
        if(bf.dirty==1)list=Fmt("%s",bf.pendingName(0));
        else list=Fmt("%s  +  %d 项，逐项核对",bf.pendingName(0),bf.dirty-1);
      }
      text(45,153,710,list,17,primary);
      text(45,195,715,"保存将写入当前整份飞控配置，包括由其他工具做的改动。",17,amber);
    }else if(routeConfirm){routeSummary();}
    else if(!st.inputKey&&e.p.key==150){profileSummary();}
    else if(!st.inputKey&&e.action==EditFilterPair&&e.request==92){filterSummary();}
    else if(namedConfirm){
      text(44,108,710,bf.cliName,19);
      text(44,152,319,e.value,17,muted,Center);icon(IC(arrow),380,152,21,dull);
      text(405,152,345,namedValue(st.number),17,primary,Center);
      text(44,195,714,settingSlot(bf.cliName)?"请核对接线、功能分配和波特率，保存后重启验证。":
        "将再次核对参数类型、范围和当前值。保存后按需重启。",17,amber);
    }else{
      text(44,109,700,e.title,19);
      text(43,154,301,e.value,22,muted,Center);
      icon(IC(arrow),380,154,24,dull);
      auto out=st.inputKey?Fmt("%s",*st.input?st.input:"未命名"):display(e,st.number);
      text(406,154,341,out,22,primary,Center);
      text(44,197,700,e.request==120?"舵机可能立即动作。断开执行器电源，确认行程和方向。":
           e.request==44?"保持接收机供电，改平滑参数后可能需要保存并重启。":
           e.request==132||e.request==133?"GPS 与航向会影响救援，请在地面复核定位、航向与返航配置。":
           e.request==40||e.request==56?"电表标定会影响电压与消耗告警，请对照测量仪表核对。":
           e.request==131?"核对实际电机磁极数与 KV，错误数值会影响转速计算。":
           e.request==92?"改动滤波会影响噪声和发热。低通频率设为零会关闭此项。":
            e.request==111&&e.p.off==22?"切换算法将改变各轴实际手感，请重新核对三轴角速度。":
           e.request==36?"确认当前飞控已编译此功能，保存后请重启核对。":
           e.request==88&&(e.p.off==3||e.p.off==8)?"核对天线、散热和当地功率限制。档位标签不等于实测功率。":
           e.request==88?"切换会使视频中断。先确认当地频率要求和同场飞手频道。":
           e.request==84&&e.p.part==8?"检查 OSD 单位及告警阈值。修改后需在眼镜内核对。":"更改会立即影响飞控运行参数。回读一致后可另行保存。",17,amber);
    }
    auto& id=bf.b[160];
    text(29,246,748,Fmt("飞控  %s     UID  ...%02X%02X%02X    PID %d    RATE %d",
       versionName(bf).s,id.b(9),id.b(10),id.b(11),bf.status.pid+1,bf.status.rate+1),17,muted,Center);
    text(27,283,744,"确认飞控身份与参数，拆除桨叶，锁定并保持油门低位。",17,white,Center);
    box(63,310,674,53,st.acknowledged?shade():raised,12);
    rim(83,324,24,24,st.acknowledged?primary:dull,6,2);
    if(st.acknowledged)icon(IC(ok),95,336,18,primary);
    text(121,336,591,"我已拆桨并核对配置，知道地面站不会自动恢复改动",17,st.acknowledged?primary:white);
    hit(63,310,674,53,BfChoice,1);
    bool allowed=save?bf.canSave():bf.writable();
    bool ready=allowed&&radio.canWrite()&&st.acknowledged&&now-st.guardTime>=75;
    btn(21,398,271,58,"取消",Back);
    btn(306,398,473,58,!allowed||!radio.canWrite()?"当前状态不允许写入":save?"保存整份配置并回读":"临时写入并回读",BfWrite,save,0,true,ready);
  }
