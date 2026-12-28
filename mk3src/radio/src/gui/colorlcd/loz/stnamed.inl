// SPDX-License-Identifier: GPL-2.0-or-later
  bool namedConfirm=false,settingLoaded=false;
  int choicePage=0;
  const char* settingError=nullptr;
  void askSetting(const char* name){
    live=false;routeConfirm=namedConfirm=false;settingLoaded=false;
    if(bf.busy()||!bf.canQuery()||bf.api!=49){notify("需等待读取完成并确认版本");return;}
    if(!bf.setCli(name)){notify("参数名无效");return;}
    st.inputKey=0;st.selected.p=Param(CustomGet,0);st.selected.request=CustomGet;
    st.selected.action=EditSetting;assign(st.selected.title,bf.cliName);
    const int slot=settingSlot(bf.cliName);
    uint8_t list[32]={CustomGet,CustomInfo,Info2,Info3,Info4};int n=5;
    auto item=indexed49(bf.cliName);
    if(item){
      if(requireBlock(item))n=0;
      list[n++]=item->key;
      if(item->paired())list[n++]=item->key==112?94:112;
    }else if(isBinding(slot)){
      list[n++]=PortsV2;for(int k:uartBindings)list[n++]=k;
    }else if(slot>=MspSpeedA&&slot<=MspSpeedC)list[n++]=MspA+slot-MspSpeedA;
    enter(StationSetting);
    bf.query(list,n,now);
  }
  Fmt namedValue(int value)const{
    char v[48];
    return bf.spec.format(value,v,sizeof(v))?Fmt("%s",v):Fmt("--");
  }
  void blockEditorLink(const LegacyName& item){
    st.rowCount=0;legacyItem(item);
    const auto& row=st.list[0];auto why=reasonFor(row);
    text(39,144,708,row.value,19,primary);
    text(30,216,740,Fmt("MSP   %d    /    %d B",readCode(item.key,bf.api),bf.b[item.key].n),19,muted,Center);
    text(30,268,740,*why?why:requireBlock(&item)?"此项需要核对关联字段，请用配置块编辑":
        "飞控缺少单项说明，可用已识别的配置块编辑",19,white,Center);
    text(30,321,740,"只对已核对的配置布局开放，写入之前会再次读取原值",15,muted,Center);
    btn(20,395,206,59,"返回",Back);
    btn(237,395,214,59,"重新读取",BfNamed,3);
    btn(463,395,317,59,"进入编辑",BfNamed,5,0,true,!*why);
  }
  void settingEditor(){
    top("单项参数",Fmt("MSP  1.%d    /    %s",bf.api,simulation()?"本地模拟":"飞控回传"));
    auto& spec=bf.spec;auto& e=st.selected;
    box(20,75,760,102,panel,14);
    text(39,102,714,bf.cliName,22,white);
    if(bf.busy()){
      text(39,143,703,"读取当前值与飞控提供的约束",17,muted);
      meter(60,265,680,7,bf.done()+1,bf.total()+1,primary);
      btn(230,397,340,59,"取消读取",Back);return;
    }
    auto item=indexed49(bf.cliName);
    if(item&&requireBlock(item)){blockEditorLink(*item);return;}
    if(!settingLoaded){
      settingError=spec.parse(bf.b,bf.cliName);
      if(!settingError){
        e.base=st.number=spec.base;e.range=Limits(spec.lo,spec.hi);
        assign(e.value,spec.current);choicePage=spec.choices?spec.base/9:0;
      }
      settingLoaded=true;
    }
    if(settingError||!spec.ready){
      if(item&&bf.b[item->key].n){blockEditorLink(*item);return;}
      auto& a=bf.b[CustomGet];
      text(39,144,700,a.n?keyText(a,int(strlen(bf.cliName))+3):Fmt("%s",apiMessage(a)),19,muted);
      text(30,246,740,"无法修改此项",22,white,Center);
      text(30,296,740,!a.n?"飞控未返回当前值，请检查版本、功能和回传带宽":
            settingError?settingError:"需要重新读取",17,muted,Center);
      btn(22,395,360,59,"返回",Back);
      btn(395,395,383,59,"重新读取",BfNamed,3,0,true);return;
    }
    text(40,143,298,e.value,19,muted);
    icon(IC(arrow),339,142,21,dull);
    text(378,143,370,namedValue(st.number),19,primary);
    if(spec.choices){
      for(int i=0;i<9;i++){
        int ix=choicePage*9+i;if(ix>=spec.choices)break;
        btn(20+(i%3)*257,189+(i/3)*54,246,47,namedValue(ix),BfNamed,0,ix,ix==st.number);
      }
      if(spec.choices>9){
        btn(20,358,54,39,"-",BfNamed,1,-1);
        text(79,377,85,Fmt("%d / %d",choicePage+1,(spec.choices+8)/9),17,muted,Center);
        btn(165,358,54,39,"+",BfNamed,1,1);
      }
    }else{
      meter(34,204,731,6,st.number-spec.lo,spec.hi-spec.lo,primary);
      text(23,243,canInput()?559:754,Fmt("飞控允许范围     %d    –    %d",spec.lo,spec.hi),17,muted,Center);
      if(canInput())btn(592,219,186,46,"输入数值",BfNumber,InputShow);
      const int span=spec.hi-spec.lo;
      const int big=span>50000?10000:span>5000?1000:100;
      const int step[]={-big,-100,-10,-1,1,10,100,big};
      const int n=big>100?8:6;
      for(int i=0;i<n;i++){
        int d=step[i+(n==6)];bool valid=abs(d)<=span&&(d>0?st.number<spec.hi:st.number>spec.lo);
        btn(20+770*i/n,277,770/n-9,56,Fmt("%+d",d),BfDelta,d,0,false,valid);
      }
    }
    const char* why=spec.check(st.number,bf.cliName,bf.b);
    if(bf.mixedEdit(CustomGet))why="请先保存其他页面的修改";
    else if(bf.dirty>=12&&!bf.pendingKey(CustomGet))why="请先保存现有参数";
    else if(!bf.writable()||!radio.canWrite())why="当前连接不允许写入";
    int x=spec.choices>9?226:22;
    text(x,377,775-x,why?why:settingSlot(bf.cliName)?"保存后重启核对接线与功能":"仅写入此参数，再次读取确认",17,why?muted:primary,Center);
    btn(21,410,202,51,"取消",Back);btn(234,410,206,51,"恢复原值",BfNamed,2);
    btn(451,410,327,51,"核对修改",BfNamed,4,0,true,!why);
  }
  void settingAction(int action,int arg){
    if(page!=StationSetting||bf.busy())return;
    auto& spec=bf.spec;
    if(action==3){askSetting(bf.cliName);return;}
    if(action==5){
      auto item=indexed49(bf.cliName);
      if(!item||(!requireBlock(item)&&bf.spec.ready))return;
      st.rowCount=0;legacyItem(*item);picked(0);return;
    }
    if(!spec.ready||!settingLoaded)return;
    if(action==0&&arg>=0&&arg<spec.choices)st.number=arg;
    if(action==1&&spec.choices>9){int n=(spec.choices+8)/9;choicePage=(choicePage+n+arg)%n;}
    if(action==2){st.number=spec.base;choicePage=spec.choices?spec.base/9:0;}
    if(action==4&&!spec.check(st.number,bf.cliName,bf.b)&&bf.writable()&&!bf.mixedEdit(CustomGet)){
      st.acknowledged=false;st.guardTime=now;routeConfirm=false;namedConfirm=true;enter(StationConfirm);
    }
  }
  void namedPort(const char* title,int key){
    auto v=portValue(key);
    if(!bf.b[key].n)requestRow(title,key);
    else if(key==RxPort||vcpName(v.s))row(title,v,"保护接收机与 USB 恢复通路",key);
    else if(key>=MspSpeedA&&key<=MspSpeedC&&vcpName(portValue(MspA+key-MspSpeedA).s))
      row(title,v,"保留 USB 的 MSP 配置",key);
    else actionRow(title,v,EditSetting,key,CustomGet);
  }
  void settingCatalogPage(){
    if(bf.api!=49){
      row("参数库","需要 MSP 1.49","旧版请通过各功能页使用独立 MSP 命令");
      actionRow("模式拨杆","调整范围",JumpSection,BModes*10);
      actionRow("串口功能","分配外设",JumpSection,BPorts*10);
      actionRow("PID 与滤波","进入调校",JumpSection,BPid*10);
      return;
    }
    if(st.detail<0||st.detail>=settingGroupCount){
      for(int i=0;i<settingGroupCount;i++){
        auto& g=settingGroups[i];actionRow(g.title,Fmt("%d 项",g.count),OpenSettingGroup,i);
      }
    }else{
      auto& g=settingGroups[st.detail];
      actionRow("返回参数库",g.title,ShowDetails);
      for(int i=0;i<g.count;i++)actionRow(settingCatalog[g.first+i],"查询",CatalogSetting,g.first+i);
    }
  }
