// SPDX-License-Identifier: GPL-2.0-or-later
  AdjRoute adjDraft;
  bool routeAdjust()const{return st.selected.action==OpenAdjustment;}
  void adjEditor(){
    auto& a=adjDraft;bool active=!a.remove;
    top(a.fresh?"新增调整范围":"调整拨杆",Fmt("SLOT  %02d    /    %d     ·     MSP  1.%d",a.slot+1,bf.b[52].n/numAdjustmentBytes(bf.api),bf.api));
    box(20,77,760,73,panel,14);
    btn(33,89,68,48,"-",BfAdjust,0,-1,false,active);
    text(116,112,567,adjustmentName(a.type,bf.api),22,primary,Center);
    btn(699,89,68,48,"+",BfAdjust,0,1,false,active);
    for(int i=0;i<2;i++){
      int x=20+385*i;
      box(x,161,375,84,panel,14);
      text(x+19,181,314,i?"调节数值的通道":"启用调整的开关",15,muted);
      btn(x+12,193,56,43,"-",BfAdjust,i+1,-1,false,active);
      btn(x+306,193,56,43,"+",BfAdjust,i+1,1,false,active);
      text(x+78,215,215,Fmt("AUX %d",1+(i?a.source:a.control)),22,white,Center);
    }
    for(int i=0;i<3;i++)btn(20+258*i,256,244,45,Fmt("%s   %d – %d",i==0?"低":i==1?"中":"高",900+400*i,1300+400*i),
      BfAdjust,3,i,a.low==16*i&&a.high==16*i+16,active);
    for(int i=0;i<2;i++){
      int x=20+385*i;
      btn(x,311,80,45,"-25",BfAdjust,4+i,-1,false,active&&(i?a.high>a.low+1:a.low>0));
      text(x+91,333,193,Fmt("%s  %d us",i?"终点":"起点",900+25*(i?a.high:a.low)),17,white,Center);
      btn(x+295,311,80,45,"+25",BfAdjust,4+i,1,false,active&&(i?a.high<48:a.low+1<a.high));
    }
    const auto why=a.check(bf.b,bf.api);
    text(22,382,755,why?Fmt("%s",why):a.remove?Fmt("将仅清除此范围"):Fmt("写入前将 AUX %d 拨出当前范围，不要拨动解锁开关。",a.control+1),17,why?muted:amber,Center);
    btn(21,408,213,52,a.fresh?"取消":a.remove?"撤销移除":"移除此条件",a.fresh?Back:BfAdjust,6);
    if(a.center||a.scale)btn(245,408,228,52,"清除中心与比例",BfAdjust,7,0,false,active);
    else btn(245,408,228,52,"恢复原值",BfRoute,ResetRoute);
    btn(484,408,295,52,a.remove?"核对移除":"核对修改",BfRoute,ReviewRoute,0,true,!why&&bf.writable());
  }
  void adjAction(int op,int d){
    if(page!=StationRoute||!routeAdjust())return;
    auto& a=adjDraft;
    int last=lastAdjustment(bf.api);
    if(op==0)a.type=(a.type-1+last+d)%last+1;
    if(op==1||op==2){
      int& target=op==1?a.control:a.source;
      int n=auxCount(bf.b[105]);
      for(int i=0;i<n;i++){
        target=(target+n+d)%n;
        if(!ModeRoute::protectedAux(bf.b,target))break;
      }
    }
    if(op==3){a.low=d*16;a.high=a.low+16;}
    if(op==4)a.low=bound(a.low+d,0,a.high-1);
    if(op==5)a.high=bound(a.high+d,a.low+1,48);
    if(op==6&&!a.fresh)a.remove=!a.remove;
    if(op==7)a.center=a.scale=0;
  }
  Fmt adjustmentLine(const AdjRoute& a)const{
    return Fmt("%s    AUX %d    %d – %d    /    AUX %d    %d + %d",adjustmentName(a.type,bf.api),
      a.control+1,900+25*a.low,900+25*a.high,a.source+1,a.center,a.scale);
  }
  void adjustmentSummary(){
    auto& a=adjDraft;AdjRoute prev;
    if(!prev.load(bf.b,bf.api,a.slot))return;
    text(40,105,717,a.fresh?Fmt("新增调整条件   %02d",a.slot+1):adjustmentLine(prev),17,muted);
    text(40,149,717,a.remove?Fmt("移除条件   %02d",a.slot+1):adjustmentLine(a),17,primary);
    text(40,195,717,"顺序为功能、启用开关与范围、调整通道、中心与比例。",17,amber);
  }
