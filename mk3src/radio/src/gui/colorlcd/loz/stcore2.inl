// SPDX-License-Identifier: GPL-2.0-or-later
  bool inSubpage()const{
    return (st.index==BCli||st.index==BModes||st.index==BAdjust||st.index==BOsd||st.index==BLed||st.index==BVtx||st.index==BPid)&&st.detail>=0;
  }
  void startText(int k){
    live=false;st.inputKey=k;
    st.keys=0;
    if(k==CustomGet)assign(st.input,bf.cliName);
    else bf.b[k].str(st.input,sizeof(st.input),2);
    enter(StationText);
  }
  void keyboard(){
    const bool cli=st.inputKey==CustomGet;
    const int limit=cli?40:nameLimit(st.inputKey);
    top(cli?"查询参数":"编辑名称",cli?"按名称读取值与类型":"ASCII   /   无线修改");
    box(22,74,757,58,panel,13);
    text(41,102,649,*st.input?st.input:cli?"输入 p_roll 等参数名":"未命名",19,*st.input?white:dull);
    text(658,102,100,Fmt("%d / %d",int(strlen(st.input)),limit),15,muted,Right);
    const char* abc=cli||st.keys?"1234567890qwertyuiopasdfghjkl_zxcvbnm":"1234567890QWERTYUIOPASDFGHJKL_ZXCVBNM";
    for(int i=0;abc[i];i++){
      int x=22+(i%10)*76,y=143+i/10*61;
      btn(x,y,69,54,Fmt("%c",abc[i]),BfKey,abc[i]);
    }
    btn(555,326,94,54,"清空",BfKey,-2);
    btn(660,326,115,54,"退格",BfKey,-1);
    if(!cli){
      btn(22,397,135,57,st.keys?"ABC":"abc",BfKey,-3);
      btn(166,397,144,57,"空格",BfKey,' ');
      btn(320,397,60,57,"-",BfKey,'-');
      btn(388,397,60,57,".",BfKey,'.');
    }else text(22,424,442,"仅接受小写字母、数字和下划线",17,muted);
    bool ready=cli?validKey(st.input):strcmp(st.input,keyText(bf.b[st.inputKey],2).s)!=0;
    btn(465,397,311,57,cli?"读取当前值":"核对修改",BfConfirm,1,0,true,ready&&int(strlen(st.input))<=limit);
  }
  void typeChar(int key){
    int n=strlen(st.input);bool cli=st.inputKey==CustomGet;
    int limit=cli?40:nameLimit(st.inputKey);
    if(key==-2)st.input[0]=0;
    else if(key==-1&&n)st.input[n-1]=0;
    else if(key==-3&&!cli)st.keys=1-st.keys;
    else if(n<limit&&key>=32&&key<=126){
      if(cli&&!((key>='a'&&key<='z')||(key>='0'&&key<='9')||key=='_'))return;
      st.input[n]=char(key);st.input[n+1]=0;
    }
  }
  void resultPage(){
    const bool alert=bf.uncertain;
    top("写入结果",simulation()?"本地模拟":"Betaflight");
    box(23,83,753,239,panel,16);
    auto tone=alert?red:bf.dirty?amber:primary;
    icon(alert?IC(warn):IC(info),400,134,30,tone);
    text(45,191,710,alert?"写入或待保存状态未确认":bf.message,22,tone,Center);
    text(45,246,710,alert?"停止调试，保持锁定。用 USB 核对整份配置后再继续。":
      bf.dirty?"飞控内存中有修改，永久保存是独立操作。":"需要重启的参数请在拆桨状态下断电复核。",17,muted,Center);
    btn(23,373,355,60,"返回列表",Back);
    if(alert)btn(394,373,382,60,"我已用 USB 核对，清除会话",BfCancel,2,0,true);
    else btn(394,373,382,60,bf.dirty?"核对永久保存":"重新读取",bf.dirty?BfSave:BfRefresh,0,0,true,!bf.dirty||bf.canSave());
  }
  void execute(int taskId,int arg){
    st.help=0;
    switch(taskId){
      case JumpSection:loadTab(arg/10,arg%10);return;
      case ShowDetails:st.detail=-1;st.turn=st.item;break;
      case EditFilterPair:openFilterPair();return;
      case EditSetting:askSetting(arg?settingName(arg):bf.cliName);return;
      case CatalogSetting:if(arg>=0&&arg<settingCount)askSetting(settingCatalog[arg]);return;
      case OpenSettingGroup:
        st.detail=arg;st.item=st.turn;st.turn=0;
        if(binaryIndex())schedule();
        break;
      case OpenMode:case OpenPort:case OpenAdjustment:openRoute();return;
      case OpenOSD:case OpenLED:case OpenPalette:case OpenVtx:
        st.item=st.turn;st.turn=0;st.detail=arg;st.help=taskId;
        if(taskId==OpenOSD)st.element=arg;
        break;
      case ShowRates:st.detail=0;st.item=st.turn;st.turn=0;break;
      case OpenCLI:startText(CustomGet);return;
      case GetCLI:
        if(!bf.busy()&&bf.setCli(settingName(arg)))loadTab(BCli,0);
        else notify("等待读取完成");
        return;
      case CompareSnapshot:loadTab(BBackups,1);return;
      case MakeSnapshot:saveSnapshot();break;
      case GetBundle:loadTab(BBackups,0);return;
      case OpenPreset:loadTab(BPid);return;
      default:break;
    }
    first=true;changed=true;
  }
  void stationBack(){
    if(numberVisible){numberVisible=false;first=changed=true;return;}
    if(bf.writing){notify("写入过程中可停止后续请求");return;}
    if(page==StationSetting){
      if(bf.busy())bf.stop();
      namedConfirm=false;settingLoaded=false;enter(Ground);return;
    }
    if(page==StationRoute){stopLearn();routeConfirm=false;enter(Ground);return;}
    if(page==StationConfirm){
      if(namedConfirm){namedConfirm=false;enter(StationSetting);return;}
      if(routeConfirm){routeConfirm=false;enter(StationRoute);return;}
      enter(st.inputKey?StationText:StationEdit);return;
    }
    if(page!=Ground){
      const bool switched=page==GroundLeave&&st.selected.p.key==150&&bf.canQuery()&&!bf.uncertain;
      enter(Ground);if(switched)schedule();return;
    }
    if(inSubpage()){
      st.detail=-1;st.turn=st.item;first=true;return;
    }
    live=false;bf.stop();go(Home);
  }
  void stationAction(const Hit& h){
    if(numberVisible&&h.act!=BfNumber)return;
    switch(h.act){
      case BfSelect:
        if(page==StationEdit&&st.selected.p.key==150&&st.selected.range.ok(h.a))st.number=h.a;
        break;
      case BfPair:filterKey(h.a,h.b);break;
      case BfNumber:numberKey(h.a);break;
      case BfPage:loadTab(h.a,h.b);break;
      case BfGroup:loadTab(st.index,h.a);break;
      case BfTurn:
        if(h.b==1){st.bank=(st.bank+4+h.a)%4;first=true;}
        else stationTurn(h.a);
        break;
      case BfLoad:live=false;bf.stop();quickTabs=false;enter(GroundIndex);break;
      case BfRefresh:
        restoreRead=hadStationLink=qualifying=false;live=false;
        if(page!=Ground)enter(Ground);
        if(bf.busy())bf.stop();
        else schedule(false,!bf.usable&&!bf.dirty);
        break;
      case BfLive:
        if(live){live=false;bf.stop();}
        else if(canLive()&&bf.canQuery()){
          liveCount=0;liveBegan=now;live=true;
          liveErrors=bf.io.failures;if(!bf.busy())schedule(true);
        }
        break;
      case BfEntry:picked(h.a);break;
      case BfDelta:
        st.number=h.a?bound(st.number+h.a,st.selected.range.lo,st.selected.range.hi):st.selected.base;
        break;
      case BfButton:live=false;execute(h.a,h.b);break;
      case BfChoice:
        if(h.a==1){st.acknowledged=!st.acknowledged;st.guardTime=now;}
        if(h.a==2)st.profile=h.b;
        if(h.a==3){traceAxis=h.b;plotCount=0;seenSample=0;}
        if(h.a==4)st.curve=h.b;
        if(h.a==5){st.detail=-1;st.turn=st.item;}
        if(h.a==6){st.element=h.b;}
        if(h.a==7)osdSelect();
        if(h.a==8)osdTarget(h.b);
        if(h.a==9)togglePin();
        if(h.a==10){quickTabs=h.b==1;first=true;}
        break;
      case BfAdjust:adjAction(h.a,h.b);break;
      case BfNamed:settingAction(h.a,h.b);break;
      case BfRoute:routeAction(h.a,h.b);break;
      case BfConfirm:
        routeConfirm=namedConfirm=false;
        if(st.inputKey==CustomGet){
          if(bf.setCli(st.input)){enter(Ground);schedule();}
          else notify("参数名不符合要求");
        }else{
          st.acknowledged=false;st.guardTime=now;enter(StationConfirm);
        }
        break;
      case BfSave:
        if(!bf.canSave())return;
        live=false;st.acknowledged=false;st.guardTime=now;enter(StationSaving);
        break;
      case BfWrite:{
        if(!(page==StationSaving?bf.canSave():bf.writable())||!radio.canWrite()||!st.acknowledged||now-st.guardTime<75||
          (page!=StationSaving&&page!=StationConfirm))return;
        bool ok=page==StationSaving?bf.save(now):namedConfirm?
          bf.applySetting(st.number,now):routeConfirm?
          (routeAdjust()?bf.applyAdjustment(adjDraft,now):routeMode()?bf.applyMode(modeDraft,now):bf.applyPort(portDraft,now)):
          !st.inputKey&&st.selected.p.key==150?bf.switchProfile(st.selected.p.off,st.number-1,now):
          !st.inputKey&&st.selected.action==EditFilterPair&&st.selected.request==92?bf.applyPair(filterDraft,now):st.inputKey?
          bf.applyName(st.inputKey,st.input,now):bf.apply(st.selected.p,st.number,now);
        st.acknowledged=false;
        if(ok)waitingForWrite=true;
        else notify("未写入，请重新读取并核对");
        break;
      }
      case BfCancel:
        if(h.a==2&&!bf.busy()){
          bf.acknowledge();enter(Ground);schedule(false,true);
        }else if(bf.busy()){bf.stop();waitingForWrite=false;enter(GroundLeave);}
        break;
      case BfAcknowledge:enter(GroundLeave);break;
      case BfKey:typeChar(h.a);break;
      default:break;
    }
  }
  bool waitingForWrite=false;
  void station(){
    if(numberVisible){if(canInput()){numberPanel();return;}numberVisible=false;}
    if(page==GroundIndex){stationIndex();return;}
    if(page==StationSetting){settingEditor();return;}
    if(page==StationRoute){if(routeAdjust())adjEditor();else if(routeMode())modeEditor();else portEditor();return;}
    if(page==StationEdit){if(st.selected.action==EditFilterPair)filterPanel();else adjustPage();return;}
    if(page==StationInfo){detail();return;}
    if(page==StationText){keyboard();return;}
    if(page==StationSaving||page==StationConfirm){confirm(page==StationSaving);return;}
    if(page==GroundLeave){resultPage();return;}
    toolbar();rail();tabs();
    st.rowCount=0;st.clipped=false;st.pages=1;
    bool ready=bf.canQuery();
    if(!ready&&st.index!=BSupport&&st.index!=BFirmware&&!(st.index==BCli&&st.sub==2)&&
       !(st.index==BBackups&&st.sub==2)&&!(st.index==BMotors&&st.sub==4))offline();
    else if(!pageContent())listRows();
    footer();
  }
