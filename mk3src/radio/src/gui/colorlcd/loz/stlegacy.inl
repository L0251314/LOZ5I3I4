// SPDX-License-Identifier: GPL-2.0-or-later
  bool binaryIndex()const{return bf.api>=45&&bf.api<=48;}
  template<class F> void indexItems(F visit)const{
    if(st.sub==0){
      const auto item=legacyFind(bf.cliName,bf.api);
      if(item)visit(*item);
    }else if(st.sub==1){
      for(const char* name:legacyCommon){
        const auto item=legacyFind(name,bf.api);
        if(item)visit(*item);
      }
    }else if(st.detail>=0&&st.detail<legacyGroupCount){
      for(const auto& item:legacyNames)
        if(item.group==st.detail&&item.available(bf.api))visit(item);
    }
  }
  void legacyItem(const LegacyName& item){
    int k=item.key;
    auto& a=bf.b[k];
    if(!a.n){requestRow(item.name,k);return;}
    int off=item.offset(a);
    if(off<0){row(item.name,"无 ADC 电表","未取得板载传感器 ID 10 的完整记录",k);return;}
    field(item.name,k,off,item.width,"",item.part);
    auto& entry=st.list[st.rowCount-1];
    if(!entry.range.width||!item.paired())return;
    int axis=k==112?off/3:off-39;
    const auto& basic=bf.b[112];const auto& extra=bf.b[94];
    if(basic.n!=15||extra.n!=61){
      entry.range=Limits();assign(entry.reason,"读取 D 项与上下限后才能修改");return;
    }
    const int normal=basic.b(axis*3+2),alt=extra.b(axis+39);
    bool lower=(bf.api>=47)==(k==112);
    int other=k==112?alt:normal;
    if(lower&&other)entry.range.hi=other;
    if(!lower&&alt)entry.range.lo=other;
  }
  void binaryIndexPage(){
    if(!st.sub){
      actionRow("查询参数名",*bf.cliName?bf.cliName:"点击输入",OpenCLI);
      if(*bf.cliName){
        auto item=legacyFind(bf.cliName,bf.api);
        if(item)legacyItem(*item);
        else row("参数名","未收录","此版本使用独立 MSP 命令，请从参数库选取名称");
      }
      actionRow("常用参数","直接查看数值",JumpSection,BCli*10+1);
      actionRow("浏览参数库",Fmt("%d 项    /    %d 类",legacyCount(-1,bf.api),legacyGroupCount),JumpSection,BCli*10+2);
      actionRow("模式拨杆","输入与范围",JumpSection,BModes*10);
      actionRow("串口功能","分配外设",JumpSection,BPorts*10);
    }else if(st.sub==2&&st.detail<0){
      for(int i=0;i<legacyGroupCount;i++)
        actionRow(legacyGroups[i],Fmt("%d 项",legacyCount(i,bf.api)),OpenSettingGroup,i);
    }else{
      if(st.sub==2&&st.detail>=0&&st.detail<legacyGroupCount)actionRow("返回参数库",legacyGroups[st.detail],ShowDetails);
      indexItems([&](const LegacyName& item){legacyItem(item);});
    }
  }
