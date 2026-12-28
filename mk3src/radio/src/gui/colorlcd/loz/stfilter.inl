// SPDX-License-Identifier: GPL-2.0-or-later
  FilterPair filterDraft;
  int filterSide=0;
  const char* filterLabel()const{
    switch(filterDraft.index){
      case 5:return "陀螺仪陷波 1";
      case 9:return "D 项陷波";
      case 13:return "陀螺仪陷波 2";
      case 29:return "陀螺仪动态低通";
      default:return "D 项动态低通";
    }
  }
  const char* filterSideLabel(int i)const{
    return filterDraft.dynamic()?(i?"上限":"下限"):(i?"截止频率":"中心频率");
  }
  Fmt filterValues(int a,int b)const{
    if(!a&&!b)return Fmt("关闭");
    return Fmt("%d   /   %d Hz",a,b);
  }
  void openFilterPair(){
    const int off=st.selected.p.off;
    if(!bf.writable()||!filterDraft.load(bf.api,bf.b[92],off)){notify("请重新读取滤波配置");return;}
    filterSide=off==filterDraft.index?0:1;
    st.inputKey=0;routeConfirm=namedConfirm=false;
    enter(StationEdit);
  }
  void filterKey(int code,int value){
    if(page!=StationEdit||st.selected.action!=EditFilterPair)return;
    if(code==2)filterDraft.hz[0]=filterDraft.hz[1]=0;
    if(code==3)filterDraft.load(bf.api,bf.b[92],filterDraft.index);
    if(code<0||code>1)return;
    filterSide=code;
    if(value){
      int& hz=filterDraft.hz[code];hz=bound(hz+value,0,1000);
    }else{
      auto& e=st.selected;e.base=bf.b[92].w(filterDraft.index+code*2);
      e.range=Limits(0,1000,2);
      assign(e.title,Fmt("%s   /   %s",filterLabel(),filterSideLabel(code)));
      st.number=filterDraft.hz[code];numberKey(InputShow);
    }
  }
  void filterPanel(){
    auto& f=filterDraft;auto& b=bf.b[92];
    top(filterLabel(),"Hz    /    同时修改两项");
    for(int i=0;i<2;i++){
      int x=20+386*i;
      box(x,78,373,205,panel,14);
      text(x+17,106,156,filterSideLabel(i),19,white);
      text(x+175,106,177,Fmt("原值  %d Hz",b.w(f.index+2*i)),15,muted,Right);
      btn(x+14,133,345,71,Fmt("%d Hz     /     输入",f.hz[i]),BfPair,i,0,filterSide==i);
      for(int j=0;j<4;j++){
        int d=j==0?-10:j==1?-1:j==2?1:10;
        btn(x+14+j*88,217,80,50,Fmt("%+d",d),BfPair,i,d,false,d<0?f.hz[i]>0:f.hz[i]<1000);
      }
    }
    const char* why=f.check(bf.api,b);
    text(23,315,754,why?why:(!f.hz[0]?"将关闭此滤波器，请评估噪声与电机发热风险":
        "两个频率将同时临时写入，回读后请检查电机温度与振动"),17,why?muted:amber,Center);
    text(23,358,754,"仅用于人工调参。拆桨测试，保留原始配置。",15,muted,Center);
    btn(20,397,165,60,"取消",Back);
    btn(195,397,166,60,"关闭此项",BfPair,2);
    btn(371,397,165,60,"恢复原值",BfPair,3);
    btn(546,397,234,60,"核对修改",BfConfirm,0,0,true,!why&&bf.writable());
  }
  void filterSummary(){
    int i=filterDraft.index;auto& b=bf.b[92];
    text(44,108,710,Fmt("%s     /     %s 与 %s",filterLabel(),filterSideLabel(0),filterSideLabel(1)),19);
    text(44,152,319,filterValues(b.w(i),b.w(i+2)),19,muted,Center);icon(IC(arrow),380,152,21,dull);
    text(405,152,345,filterValues(filterDraft.hz[0],filterDraft.hz[1]),19,primary,Center);
    text(44,195,714,"改动滤波会影响噪声和发热。请确认这两个频率适用于当前飞机。",17,amber);
  }
