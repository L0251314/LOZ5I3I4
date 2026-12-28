// SPDX-License-Identifier: GPL-2.0-or-later
  ModeRoute modeDraft;
  PortRoute portDraft;
  int routePage=0;
  const char* learnMessage=nullptr;
  bool learning=false,baseline=false;
  uint16_t auxStart[14]{};
  uint32_t beganLearning=0,learnRead=0,lastSample=0,learnErrors=0;
  bool routeConfirm=false;
  enum RouteButton {ModeCycle,AuxCycle,ModePreset,LowDelta,HighDelta,Logic,Learn,
    DeleteMode,PortFunction,PortBank,PortBaud,ReviewRoute,ResetRoute};
  Fmt shortMode(int id)const{
    int i=modeIndex(bf.b[119],id);
    if(i>=0&&id>=40&&id<=43)return modeName(bf.b[116],bf.b[119],i);
    return Fmt("%s",modeTitle(id));
  }
  bool newMode()const{return ModeRoute::empty(bf.b,modeDraft.slot);}
  bool routeMode()const{return st.selected.action==OpenMode;}
  void stopLearn(){
    if(learning&&bf.busy()&&!bf.writing)bf.stop();
    learning=false;baseline=false;
  }
  void openRoute(){
    live=false;routeConfirm=namedConfirm=false;learnMessage=nullptr;
    if(!bf.writable()){notify("等待读取飞控完成");return;}
    if(routeAdjust()){
      int i=st.selected.arg;
      if(i<0)i=AdjRoute::freeSlot(bf.b[52],bf.api);
      if(!adjDraft.load(bf.b,bf.api,i)){notify("请检查模式表与可用通道");return;}
    }else if(routeMode()){
      int arg=st.selected.arg;
      if(!modeDraft.load(bf.b,arg<0?ModeRoute::freeSlot(bf.b):arg,arg<-1?-arg-2:-1)){
        notify("没有可用的范围或通道");return;
      }
    }else{
      if(!portDraft.load(bf.api,bf.b[PortsV2],st.selected.arg)){notify("此端口受保护");return;}
      routePage=portDraft.choice/9;
    }
    st.inputKey=0;enter(StationRoute);
  }
  void learnTick(){
    if(!learning)return;
    if(page!=StationRoute||!bf.canQuery()||bf.uncertain||now-beganLearning>=1200||
       bf.io.failures!=learnErrors){
      stopLearn();learnMessage="识别停止，请手动选 AUX";changed=true;return;
    }
    if(bf.busy())return;
    const auto& rc=bf.b[105];
    if(!auxCount(rc)){stopLearn();learnMessage="没有有效的通道数据";changed=true;return;}
    if(lastSample!=rc.stamp){
      int pick=-1,pulse=0;
      for(int i=0;i<auxCount(rc);i++){
        int val=rc.w(8+i*2);
        if(!baseline){auxStart[i]=val;continue;}
        if(ModeRoute::protectedAux(bf.b,i)||val<850||val>2150||
           auxStart[i]<850||auxStart[i]>2150||abs(int(auxStart[i])-val)<280)continue;
        if(pick>=0){stopLearn();learnMessage="请只拨动一个开关";changed=true;return;}
        pick=i;pulse=val;
      }
      baseline=true;lastSample=rc.stamp;changed=true;
      if(pick>=0){
        modeDraft.aux=pick;modeDraft.low=pulse<1300?0:pulse<1700?16:32;
        modeDraft.high=modeDraft.low+16;stopLearn();
        learnMessage="已匹配，请核对通道与范围";changed=true;return;
      }
    }
    if(now-learnRead>=25){
      const uint8_t keys[]={105};learnRead=now;
      if(!bf.query(keys,1,now,false,true))stopLearn();
    }
  }
  void modeEditor(){
    auto& m=modeDraft;
    bool fresh=newMode();bool unlocked=!learning&&!m.remove;
    top(fresh?"新增模式范围":"模式拨杆",Fmt("SLOT  %02d    /    %d     ·     25 us",m.slot+1,bf.b[34].n/4));
    box(20,77,371,86,panel,14);box(402,77,378,86,panel,14);
    text(39,98,230,"飞行模式",15,muted);text(422,98,220,"辅助通道",15,muted);
    btn(33,112,49,42,"-",BfRoute,ModeCycle,-1,false,unlocked);
    btn(330,112,49,42,"+",BfRoute,ModeCycle,1,false,unlocked);
    text(85,133,242,shortMode(m.id),19,white,Center);
    btn(415,112,48,42,"-",BfRoute,AuxCycle,-1,false,unlocked);
    btn(592,112,48,42,"+",BfRoute,AuxCycle,1,false,unlocked);
    text(466,133,123,Fmt("AUX %d",m.aux+1),22,primary,Center);
    btn(650,93,117,57,learning?"停止识别":"拨动识别",BfRoute,Learn,0,learning,!m.remove);
    int lo=900+25*m.low,hi=900+25*m.high;
    auto& rc=bf.b[105];int val=rc.w(8+2*m.aux);
    bool recent=rc.n&&now-rc.stamp<=200&&val>=800&&val<=2200;
    box(20,174,760,98,panel,14);
    text(40,199,320,Fmt("%d  –  %d   us",lo,hi),19,primary);
    text(370,199,388,learning?(baseline?Fmt("请拨动一个非解锁开关"):Fmt("正在读取基准，请保持不动")):
      recent?Fmt("AUX %d    %d us    %s",m.aux+1,val,val>=lo&&val<hi?"范围内":"范围外"):Fmt("可点拨动识别获取新值"),17,muted,Right);
    box(48,222,704,8,raised,4);
    box(48+704*m.low/48,222,704*m.high/48-704*m.low/48,8,primary,4);
    if(recent)box(45+704*bound(val-900,0,1200)/1200,215,6,22,white,3);
    for(int i=0;i<5;i++)text(23+i*176,251,50,Fmt("%d",900+i*300),15,muted,Center);
    for(int i=0;i<3;i++)btn(20+i*145,282,136,46,i==0?"低位":i==1?"中位":"高位",BfRoute,ModePreset,i,
                         m.low==i*16&&m.high==i*16+16,unlocked);
    btn(457,282,158,46,"OR   或",BfRoute,Logic,0,!m.logic,unlocked);
    btn(624,282,156,46,"AND   且",BfRoute,Logic,1,m.logic,unlocked);
    btn(20,338,181,45,"起点  -25",BfRoute,LowDelta,-1,false,unlocked&&m.low>0);
    btn(211,338,180,45,"起点  +25",BfRoute,LowDelta,1,false,unlocked&&m.low+1<m.high);
    btn(402,338,182,45,"终点  -25",BfRoute,HighDelta,-1,false,unlocked&&m.low+1<m.high);
    btn(594,338,186,45,"终点  +25",BfRoute,HighDelta,1,false,unlocked&&m.high<48);
    const char* reason=m.check(bf.b);
    btn(20,404,172,54,fresh?"取消":m.remove?"撤销移除":"移除此条件",fresh?Back:BfRoute,DeleteMode,0,false,!learning);
    const char* hint=m.remove?"仅清除此范围":learning?"只读取通道，不写入":reason?reason:
      learnMessage?learnMessage:"起点包含，终点不包含";
    text(202,431,326,hint,tw(hint,17)>322?15:17,m.remove?red:learnMessage&&!reason?primary:muted,Center);
    btn(537,404,243,54,m.remove?"核对移除":"核对修改",BfRoute,ReviewRoute,0,true,!learning&&!reason&&bf.writable());
  }
  Fmt portHint(int move)const{
    auto& b=bf.b[PortsV2];
    if(move>=0)return Fmt("同时将 %s 改为%s，确认接线后再保存。",portName(b.b(1+move*9)).s,
                             (b.d(2+move*9)&1)?"仅 MSP":"未分配");
    return Fmt("按飞控接线选择，保留其他串口。保存后断电重启核对。");
  }
  void portEditor(){
    auto& p=portDraft;auto& b=bf.b[PortsV2];int off=1+p.index*9;
    int end=portChoicesN;
    while(end&&portChoices[end-1].first>bf.api)--end;
    int pages=(end+8)/9;
    top("串口快捷分配",Fmt("%s     /     MSP  1.%d",portName(b.b(off)).s,bf.api));
    box(20,76,760,56,panel,14);
    text(39,104,270,portFlags(b.d(off+1),bf.api),17,muted);
    icon(IC(arrow),280,104,19,dull);
    text(301,104,256,portChoices[p.choice].name,19,primary);
    btn(572,82,54,44,"-",BfRoute,PortBank,-1);
    text(627,104,82,Fmt("%d / %d",routePage+1,pages),17,white,Center);
    btn(711,82,54,44,"+",BfRoute,PortBank,1);
    for(int i=0;i<9;i++){
      int k=9*routePage+i;if(k>=end)break;
      btn(20+(i%3)*257,144+(i/3)*53,246,46,portChoices[k].name,BfRoute,PortFunction,k,p.choice==k);
    }
    int s=p.baudSlot();box(20,308,760,58,panel,14);
    if(s<0)text(39,337,713,"此功能不在串口表中设置波特率",17,muted,Center);
    else{
      text(40,337,232,s==0?"MSP 波特率":s==1?"GPS 波特率":"遥测波特率",17,muted);
      btn(277,315,75,44,"-",BfRoute,PortBaud,-1,false,p.speed[s]>(s==2?0:1));
      text(358,337,320,baud(p.speed[s]),22,white,Center);
      btn(685,315,75,44,"+",BfRoute,PortBaud,1,false,p.speed[s]<15);
    }
    int move;const auto why=p.check(bf.api,b,move);
    text(23,387,751,why?Fmt("%s",why):portHint(move),17,why?muted:move>=0?amber:white,Center);
    btn(20,411,206,50,"取消",Back);btn(237,411,215,50,"恢复原值",BfRoute,ResetRoute);
    btn(463,411,317,50,move>=0&&!why?"核对两个串口":"核对修改",BfRoute,ReviewRoute,0,true,!why&&bf.writable());
  }
  void routeAction(int what,int arg){
    if(page!=StationRoute)return;
    auto& m=modeDraft;auto& p=portDraft;
    if(learning&&what!=Learn)return;
    learnMessage=nullptr;
    int move;
    if(what==ReviewRoute){
      if(!bf.writable()||(routeAdjust()?adjDraft.check(bf.b,bf.api):routeMode()?m.check(bf.b):p.check(bf.api,bf.b[PortsV2],move)))return;
      st.acknowledged=false;st.guardTime=now;routeConfirm=true;enter(StationConfirm);return;
    }
    if(what==ResetRoute){openRoute();return;}
    if(routeMode()){
      switch(what){
        case ModeCycle:{
          auto& ids=bf.b[119];int k=modeIndex(ids,m.id);
          for(int i=0;i<ids.n;i++){
            k=(k+arg+ids.n)%ids.n;
            if(ModeRoute::usableMode(bf.b,ids.b(k))){m.id=ids.b(k);break;}
          }
          break;
        }
        case AuxCycle:{
          int n=auxCount(bf.b[105]);
          for(int i=0;i<n;i++){m.aux=(m.aux+n+arg)%n;if(!ModeRoute::protectedAux(bf.b,m.aux))break;}
          break;
        }
        case ModePreset:m.low=arg*16;m.high=m.low+16;break;
        case LowDelta:m.low=bound(m.low+arg,0,m.high-1);break;
        case HighDelta:m.high=bound(m.high+arg,m.low+1,48);break;
        case Logic:m.logic=arg;break;
        case DeleteMode:if(!newMode())m.remove=!m.remove;break;
        case Learn:
          if(learning)stopLearn();
          else if(bf.writable()){
            const uint8_t keys[]={105};beganLearning=learnRead=now;
            learnErrors=bf.io.failures;lastSample=bf.b[105].stamp;baseline=false;
            learning=bf.query(keys,1,now,false,true);
          }
          break;
      }
    }else{
      if(what==PortBank){
        int n=bf.api==48?3:2;routePage=(routePage+n+arg)%n;
      }else if(what==PortFunction){
        if(arg<0||arg>=portChoicesN||portChoices[arg].first>bf.api)return;
        p.load(bf.api,bf.b[PortsV2],st.selected.arg);p.choice=arg;
        if(p.baudSlot()==0&&!p.speed[0])p.speed[0]=5;
      }else if(what==PortBaud){
        int s=p.baudSlot();if(s>=0)p.speed[s]=bound(p.speed[s]+arg,s==2?0:1,15);
      }
    }
    changed=true;
  }
  Fmt modeLine(int id,int aux,int l,int h,int logic)const{
    return Fmt("%s    AUX %d    %d – %d us    %s",shortMode(id).s,aux+1,900+l*25,900+h*25,logic?"AND":"OR");
  }
  Fmt uartLine(const PortRoute& r)const{
    int s=r.baudSlot();return Fmt("%s    %s",portChoices[r.choice].name,s<0?"":baud(r.speed[s]));
  }
  void routeSummary(){
    if(routeAdjust()){adjustmentSummary();return;}
    if(routeMode()){
      auto& m=modeDraft;auto& a=bf.b[34];int o=m.slot*4;
      text(44,106,712,newMode()?Fmt("原值    空位置    %02d",m.slot+1):
           modeLine(a.b(o),a.b(o+1),a.b(o+2),a.b(o+3),bf.b[238].b(2+m.slot*3)),17,muted);
      text(44,149,712,m.remove?Fmt("移除第 %02d 条条件",m.slot+1):modeLine(m.id,m.aux,m.low,m.high,m.logic),19,m.remove?red:primary);
      text(44,195,712,"写入后请在模式页确认开关位置、范围与联动逻辑。",17,amber);
    }else{
      auto& p=portDraft;auto& a=bf.b[PortsV2];PortRoute old;int move;
      if(!old.load(bf.api,a,p.index)||p.check(bf.api,a,move))return;
      text(44,106,712,Fmt("%s     /     %s",portName(a.b(1+p.index*9)).s,uartLine(old).s),17,muted);
      text(44,149,712,uartLine(p),19,primary);
      text(44,195,712,portHint(move),17,amber);
    }
  }
