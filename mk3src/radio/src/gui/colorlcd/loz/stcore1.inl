// SPDX-License-Identifier: GPL-2.0-or-later
  SectionState st;
  bool live=false,restoreRead=false,hadStationLink=false,qualifying=false;
  uint32_t stableFrom=0;
  uint32_t lastRead=0,loadingStarted=0,seenSample=0;
  int liveCount=0,plotCount=0,traceAxis=0;
  int16_t plot[3][52]{};
  int workStep=0;
  bool canLive()const{
    switch(st.index){
      case BOverview:return st.sub==0;
      case BReceiver:return st.sub==0;
      case BModes:return st.sub<=1;
      case BGps:case BMotors:case BPower:case BServos:return st.sub==0;
      case BSensors:return st.sub==0||st.sub==1||st.sub==3;
      default:return false;
    }
  }
  void schedule(bool repeat=false,bool identify=false){
    if(bf.writing)return;
    restoreRead=qualifying=false;
    st.size=0;
    auto need=[&](int k){
      for(int i=0;i<st.size;i++)if(st.request[i]==k)return;
      if(st.size<44)st.request[st.size++]=k;
    };
    auto read=[&](std::initializer_list<int> keys){for(int k:keys)need(k);};
    auto s=st.sub;
    switch(st.index){
      case BOverview:
        if(s==0){read({108,109,130});if(!repeat)read({4,10,Craft,105});}
        if(s==1)read({105,61,116});
        if(s==2)read({4,5,Mcu,Release,10,Craft,Pilot});
        if(s==3)read({116,96,ActiveSensors});
        break;
      case BSetup:
        if(!s)read({42,90,61,36,4,10,Craft});
        if(s==1)read({96,ActiveSensors,ActiveGyro,Mcu,90});
        if(s==2)read({38,126,240,108,133});
        if(s==3)read({108,240,61});
        break;
      case BPorts:case BMav:
        read({PortsV2,54,36});
        if(st.index==BMav&&!s)for(int i=TeleA;i<=SpeedC;i++)need(i);
        if(st.index==BPorts&&s<2){
          int first=s==0?RxPort:SpeedA,last=s==0?ProtoC:MspSpeedC;
          for(int i=first;i<=last;i++)need(i);
          if(!s){need(TextPort);need(RangePort);need(FlowPort);need(CameraPort);need(GimbalPort);}
          else read({MspA,MspB,MspC,TextSpeed});
        }
        break;
      case BConfig:
        if(s==0)read({42,90,61,131,36});
        if(s==1)read({36});
        if(s==2)read({184});
        if(s==3)read({Craft,Pilot,PidTitle,RateTitle,PowerTitle,10,Msg0,Msg1,Msg2,Msg3});
        if(s==4)read({90,96,124,38});
        break;
      case BPower:
        if(!s){read({130});if(!repeat)read({32,128,129});}
        if(s==1)read({32,130,PowerProfile});
        if(s==2)read({56,128,32});
        if(s==3)read({40,129,32});
        if(s==4)read({PowerProfile,PowerTitle,32});
        break;
      case BPreset:
        if(!s)read({112,94,111,92,140,PidTitle,RateTitle});
        if(s==1)read({PidTitle,RateTitle,PowerTitle,145,140});
        break;
      case BPid:
        if(s==0)read({112,94,PidTitle,140,145});
        if(s==1)read({94,112,140});
        if(s==2||s==3)read({111,RateTitle});
        if(s==4)read({92,90,140,145});
        if(s==5)read({140,145,112,94,92});
        break;
      case BReceiver:
        if(!s)need(105);
        if(s==1||s==3)read({44,50,36});
        if(s==2)read({125,50,44});
        if(s==4)read({64,105});
        break;
      case BModes:
        if(!repeat)read({34,238,116});
        need(105);break;
      case BAdjust:read({52,34,238,105});break;
      case BFailsafe:
        if(!s)read({75,44,61});
        if(s==1)read({77,105});
        if(s==2)read({135,136});
        break;
      case BServos:
        if(!s){need(103);if(!repeat)need(120);}
        if(s==1)need(103);
        if(s==2)need(242);
        break;
      case BGps:
        if(!s)read({106,107,109});
        if(s==1)read({132,133,36});
        if(s==2)need(135);
        if(s==3)need(136);
        break;
      case BMotors:
        if(!s){need(104);if(!repeat)read({131,139,90,Reorder});}
        if(s==1)read({139,131,134});
        if(s==2)read({90,131,42,124});
        if(s==3)read({Reorder,131});
        break;
      case BOsd:read({84,189});if(s==2)need(OsdWarning);if(s==4)need(180);break;
      case BVtx:
        need(88);
        if(s<=1)for(int i=0;i<8;i++)need(Band1+i);
        if(s==0||s==2)for(int i=0;i<8;i++)need(Power1+i);
        if(s==3)read({VtxLive,PortsV2});
        break;
      case BLed:
        if(s<=1)read({48,46});
        if(s==2)need(46);
        if(s==3)read({127,46});
        if(s==4)read({LedOptions,48,36});
        break;
      case BSensors:
        if(s<=1){need(102);if(!repeat)read({108,109});}
        if(s==2)read({ActiveSensors,96,126,ActiveGyro,Mcu});
        if(s==3){need(254);if(!repeat)need(90);}
        break;
      case BBackups:
        if(s!=2)read({4,Craft,112,94,111,92,32,36,38,42,44,50,61,64,75,90,96,125,131,132,135,136,184,34,238,52,46,48,84,88,189});
        break;
      case BCli:
        if(binaryIndex()){
          indexItems([&](const LegacyName& item){
            need(item.key);
            if(item.paired())read({112,94});
          });
          break;
        }
        if(!s&&validKey(bf.cliName)){
          auto item=indexed49(bf.cliName);
          if(!requireBlock(item))read({CustomGet,CustomInfo,Info2,Info3,Info4});
          if(item){need(item->key);if(item->paired())read({112,94});}
        }
        if(s==1)for(int i=Cli1;i<=CliLast;i++)need(i);
        break;
      case BFlightPlan:read({106,107,132,135,PortsV2});break;
      case BFirmware:read({4,5,Mcu,Release});break;
      case BSupport:break;
    }
    lastRead=now;loadingStarted=now;
    if(bf.query(st.request,st.size,now,identify,repeat)&&repeat)liveCount++;
    changed=true;
  }
  void loadTab(int t,int sub=0,bool refresh=true){
    if(bf.writing||t<0||t>=BCount)return;
    live=false;bf.stop();
    st.index=t;st.bank=t/6;st.sub=bound(sub,0,catalog[t].n-1);
    st.turn=0;st.pages=1;st.item=0;st.detail=-1;st.rowCount=0;
    if(t==BBackups){hasSnapshot=false;snapshotRead=false;}
    if(t==BOsd&&sub==0)st.profile=-1;
    if(t==BSensors){plotCount=0;seenSample=0;traceAxis=0;}
    if(page!=Ground)enter(Ground);
    if(refresh)schedule();
    first=changed=true;
  }
  void openStation(){
    hadStationLink=restoreRead=qualifying=false;
    st.index=BOverview;st.sub=0;st.turn=0;st.pages=1;st.bank=0;st.item=0;st.detail=-1;
    live=false;liveCount=plotCount=0;
    if(!bf.dirty)schedule(false,bf.uncertain?false:!bf.usable);
    else schedule();
  }
  void restoreSession(){
    // Re-identify exactly once on a clean foreground link transition. Never
    // resume writes, automatic live mode, a cancelled read or a stale editor.
    if(page!=Ground||bf.dirty||bf.uncertain||bf.writing||waitingForWrite){
      hadStationLink=restoreRead=qualifying=false;return;
    }
    if(!radio.online()){
      if(hadStationLink)restoreRead=true;
      hadStationLink=qualifying=false;return;
    }
    if(!restoreRead){
      hadStationLink=bf.canQuery()&&bf.known;return;
    }
    if(!radio.groundAllowed()||bf.busy()||radio.air.lq<90){qualifying=false;return;}
    if(!qualifying){stableFrom=now;qualifying=true;changed=true;return;}
    if(now-stableFrom<85)return;
    restoreRead=qualifying=false;live=false;st.detail=-1;st.turn=0;
    hasSnapshot=false;snapshotRead=false;seenSample=0;plotCount=0;
    schedule(false,true);
  }
  void stationTick(){
    restoreSession();
    if(learning)learnTick();
    if(!bf.writing&&!waitingForWrite&&(!bf.usable||!radio.online())&&
       (page==StationEdit||page==StationText||page==StationSaving||page==StationConfirm)){
      st.acknowledged=false;routeConfirm=namedConfirm=false;enter(Ground);return;
    }
    if(!bf.writing&&!waitingForWrite&&(page==StationSetting||(page==StationConfirm&&namedConfirm))&&
       (!bf.canQuery()||bf.api!=49)){
      namedConfirm=false;settingLoaded=false;enter(Ground);return;
    }
    if(!bf.writing&&!waitingForWrite&&(page==StationRoute||(page==StationConfirm&&routeConfirm))&&
       (!bf.canQuery()||!bf.known||bf.uncertain)){
      stopLearn();routeConfirm=false;enter(Ground);return;
    }
    if(waitingForWrite&&!bf.writing){waitingForWrite=false;enter(GroundLeave);return;}
    if(st.index==BBackups&&!bf.busy()&&!snapshotRead&&bf.known){
      fetchSnapshot();snapshotRead=true;changed=true;
    }
    if(!bf.busy()&&bf.revision!=lastBfRevision)lastRead=now;
    if(st.index==BSensors){
      const Block& a=bf.b[102];
      if(a.has(0,18)&&a.stamp!=seenSample){
        if(plotCount==52){
          for(auto& v:plot)memmove(v,v+1,sizeof(int16_t)*51);
          plotCount=51;
        }
        for(int i=0;i<3;i++)plot[i][plotCount]=a.s(traceAxis*6+i*2);
        plotCount++;seenSample=a.stamp;
      }
    }
    if(page!=Ground||!canLive()||(!bf.busy()&&(!bf.canQuery()||bf.uncertain)))live=false;
    if(live&&!bf.busy()&&now-lastRead>=80){
      if(liveCount>=60||now-liveBegan>18000u){live=false;notify("连续读取已结束");}
      else if(bf.io.failures!=liveErrors){live=false;notify("链路异常，已暂停连续读取");}
      else schedule(true);
    }
  }
  uint32_t liveBegan=0,liveErrors=0;

  void toolbar(){
    const bool paused=radio.online()&&!radio.groundAllowed();
    auto ok=bf.usable&&bf.status.valid&&radio.online()&&!paused;
    auto armed=bf.status.valid&&bf.status.armed;
    box(0,0,800,62,classicBf?0x212121:panel);
    ibtn(8,8,43,45,IC(prev),Back,0,0,false);
    icon(IC(bf),74,31,30,gold);
    text(96,31,128,"Betaflight",22,white);
    box(225,14,1,33,edge);
    text(241,20,225,bf.identified?Fmt("%s    /   MSP 1.%d",versionName(bf).s,bf.api):Fmt("飞控地面站"),17);
    Color dot=bf.uncertain||armed?red:ok?green:amber;
    box(242,40,8,8,dot,4);
    const char* state=bf.uncertain?"需核对":paused?"遥控保护":armed?"解锁快照":bf.status.reboot&&ok?"待重启":ok?"锁定快照":bf.busy()?"连接中":"未连接";
    text(257,44,200,Fmt("%s%s%s",simulation()?"模拟 · ":"",state,ok&&!bf.known?" · 只读":""),13,dot);
    btn(470,9,103,44,bf.busy()?"停止":bf.usable?"刷新":"连接",BfRefresh,0,0,classicBf,!paused||bf.busy());
    btn(583,9,91,44,bf.dirty?Fmt("保存 %d",bf.dirty):Fmt("保存"),BfSave,0,0,bf.dirty>0,bf.canSave());
    bool pinnedHere=pinned()>=0;
    box(688,9,42,44,pinnedHere?shade():raised,11);
    icon(IC(star),709,31,18,pinnedHere?primary:white);
    hit(688,9,42,44,BfChoice,9);
    ibtn(740,9,48,44,IC(grid),BfLoad);
    if(bf.busy())meter(0,60,800,2,bf.done()+1,bf.total()+1,gold);
    else box(0,61,800,1,edge);
  }
  void rail(){
    box(0,62,175,418,classicBf?0x1e1e1e:0x121820);box(174,62,1,418,edge);
    const char* bank[]={"基础配置","控制与安全","飞行与显示","维护与帮助"};
    for(int i=0;i<6;i++){
      int k=st.bank*6+i;
      int y=74+i*49;
      bool on=k==st.index;
      if(on){
        box(8,y,158,44,shade(),10);box(8,y+11,3,22,primary,1);
      }
      auto c=on?primary:muted;
      icon(catalog[k].icon,32,y+22,18,c);
      text(53,y+22,111,catalog[k].title,17,c);
      hit(6,y,161,46,BfPage,k);
    }
    box(14,372,147,1,edge);
    ibtn(9,383,40,38,IC(prev),BfTurn,-1,1,false);
    ibtn(126,383,40,38,IC(next),BfTurn,1,1,false);
    text(42,402,91,Fmt("%d  /  4",st.bank+1),17,muted,Center);
    btn(11,426,152,43,bank[st.bank],BfLoad);
  }
  // Four saved shortcuts address the tab and the subtab, never a field or a write.
  bool quickTabs=false;
  int pinCode()const{return 1+st.index*6+st.sub;}
  int pinned()const{
    for(int i=0;i<4;i++)if(prefs.shortcut(i)==pinCode())return i;
    return -1;
  }
  void togglePin(){
    int pos=pinned();
    Choices saved=user.data;
    if(pos>=0){
      for(int i=pos;i<3;i++)prefs.setShortcut(i,prefs.shortcut(i+1));
      prefs.setShortcut(3,0);
    }else{
      if(prefs.shortcut(3)){notify("收藏已满，在原页面点星号取消收藏");return;}
      for(int i=3;i>0;i--)prefs.setShortcut(i,prefs.shortcut(i-1));
      prefs.setShortcut(0,pinCode());
    }
    for(int i=0;i<4;i++)saved.setShortcut(i,prefs.shortcut(i));
    notify(user.save(saved)?pos>=0?"已取消收藏":"已加入地面站常用页":"存储不可用，仅本次生效");
  }
  void fastPage(int x,int y,int w,int h,int t,int s,bool pinned=false){
    if(t<0||t>=BCount||s<0||s>=catalog[t].n)return;
    auto& a=catalog[t];
    box(x,y,w,h,pinned?shade():panel,14);
    icon(a.icon,x+24,y+h/2,18,pinned?primary:muted);
    text(x+45,y+h/2-13,w-49,a.title,15,pinned?primary:muted);
    text(x+45,y+h/2+12,w-49,a.tabs[s],17,white);
    hit(x,y,w,h,BfPage,t,s);
  }
  void fastIndex(){
    text(22,91,748,"我的收藏    /    在具体页面点右上方星号添加或取消",15,muted);
    for(int i=0;i<4;i++){
      int x=19+192*i;
      int v=prefs.shortcut(i);
      if(v>0)fastPage(x,111,184,78,(v-1)/6,(v-1)%6,true);
      else{
        box(x,111,184,78,panel,14);icon(IC(star),x+42,150,18,dull);
        text(x+65,150,113,"未收藏",17,dull);
      }
    }
    text(22,215,748,"飞场常用",15,muted);
    const int tabs[][2]={{BOverview,1},{BReceiver,0},{BModes,0},{BPower,1},
      {BPid,0},{BPid,2},{BPid,4},{BOsd,0},{BVtx,0},{BGps,0},{BSensors,0},{BBackups,0}};
    for(int i=0;i<12;i++)fastPage(19+(i%4)*192,236+i/4*78,184,70,tabs[i][0],tabs[i][1]);
  }
  void stationIndex(){
    top("Betaflight");
    btn(354,13,126,45,"全部页面",BfChoice,10,0,!quickTabs);
    btn(487,13,139,45,"常用与收藏",BfChoice,10,1,quickTabs);
    btn(633,13,147,45,"链路诊断",BfPage,BSupport);
    if(quickTabs){fastIndex();return;}
    for(int i=0;i<24;i++){
      int x=17+(i/6)*193,y=78+(i%6)*65;
      auto& a=catalog[i];bool on=i==st.index;
      box(x,y,185,56,on?shade():panel,13);
      icon(a.icon,x+25,y+28,18,on?primary:muted);
      text(x+45,y+28,136,a.title,17,on?primary:white);
      hit(x,y,185,56,BfPage,i);
    }
  }
  void tabs(){
    auto& a=catalog[st.index];
    int w=596/a.n;
    for(int i=0;i<a.n;i++){
      int x=190+w*i;
      bool active=st.sub==i;
      text(x+3,91,w-6,a.tabs[i],17,active?primary:muted,Center);
      if(active)box(x+9,112,w-18,3,primary,1);
      hit(x,65,w,50,BfGroup,i);
    }
    box(190,115,596,1,edge);
  }
  void footer(){
    box(190,421,596,1,edge);
    bool missing=!bf.usable||!bf.known||bf.uncertain||!bf.status.valid||bf.status.reboot;
    bool playing=canLive()&&bf.usable;
    int x=194;
    if(playing){
      btn(190,430,101,41,live?"停止连续":"连续读取",BfLive,0,0,live,live||bf.canQuery());
      x=304;
    }
    const char* label=bf.uncertain?"结果未知 · 点此核对":radio.online()&&!radio.groundAllowed()?"遥控优先 · 查询暂停":bf.busy()?bf.message:bf.status.valid&&bf.status.armed?"已解锁 · 查询停止":
      bf.dirty?"有更改未保存":bf.status.valid&&bf.status.reboot?"重启前只读":bf.message;
    auto color=bf.uncertain?red:bf.dirty?amber:missing?muted:dull;
    Fmt status("%s",label);
    if(bf.busy())status=Fmt("%s  %d/%d",label,bf.done(),bf.total());
    else if(!missing&&!bf.dirty)status=Fmt("%s   ·   %lu s 前",label,(unsigned long)((now-bf.b[150].stamp)/100));
    text(x,451,580-x,status,15,color);
    hit(x-2,428,580-x,46,bf.uncertain?BfAcknowledge:BfPage,BSupport);
    if(st.pages>1){
      ibtn(595,430,50,41,IC(prev),BfTurn,-1);
      text(648,450,84,Fmt("%d / %d",st.turn+1,st.pages),17,white,Center);
      ibtn(735,430,50,41,IC(next),BfTurn,1);
    }else text(584,451,194,catalog[st.index].full,15,muted,Right);
  }
  void stationTurn(int delta){
    if(page!=Ground||bf.writing)return;
    if(st.pages>1){st.turn=(st.turn+st.pages+delta)%st.pages;changed=true;}
    else loadTab((st.index+delta+BCount)%BCount);
  }
  void offline(){
    bool armed=bf.status.valid&&bf.status.armed;
    const bool paused=radio.online()&&!radio.groundAllowed();
    box(192,133,591,270,panel,18);
    if(paused){
      icon(IC(lock),488,186,30,amber);
      text(208,239,559,"遥控优先 · 地面站已暂停",22,white,Center);
      text(206,281,565,"地面拆桨后，请核对 CH5 或解锁开关及遥测",17,muted,Center);
      text(206,330,565,"保持正常通道输出，首页继续显示遥测",15,amber,Center);
      return;
    }
    icon(armed?IC(lock):IC(antenna),488,186,30,armed?amber:primary);
    text(208,239,559,bf.busy()?"正在识别飞控":armed?"飞控已解锁":restoreRead?"等待稳定回传后重新读取":bf.message,22,white,Center);
    text(206,281,565,armed?"停止无线地面站请求，保持常规遥控与遥测":
      !radio.online()?"请检查内置 ELRS、接收机供电和回传比例":
      bf.identified?"当前只读，检查版本与飞控状态后重试":"检查串口 CRSF、遥测和 MSP 回传",17,muted,Center);
    btn(323,322,330,50,bf.busy()?"停止请求":"重新连接飞控",BfRefresh,0,0,!bf.busy());
  }
