// SPDX-License-Identifier: GPL-2.0-or-later
  void profileRow(int kind){
    int current=bf.status.selected(kind),n=bf.status.groups(kind);
    const char* label=kind==0?"PID 配置组":kind==1?"Rates 配置组":"电池配置组";
    auto v=Fmt("%d  /  %d",current+1,n);
    if(n<2){row(label,v,"飞控只提供一个配置组",150);return;}
    auto& e=row(label,v,"需先刷新当前组",150);
    e.base=current+1;e.p=Param(150,kind);e.range=Limits(1,n);
  }
  void profilePicker(){
    auto& e=st.selected;
    top(e.title,Fmt("当前第 %d 组    /    共 %d 组",e.base,e.range.hi));
    box(20,82,760,70,panel,13);
    text(39,117,716,"选择目标组后先核对。切换将立即改变飞控正在使用的配置。",19,white);
    int cols=e.range.hi>6?4:e.range.hi>4?3:e.range.hi<=2?2:e.range.hi;
    for(int i=0;i<e.range.hi;i++){
      int w=770/cols;
      btn(20+i%cols*w,168+i/cols*60,w-10,51,Fmt("%d   %s",i+1,i+1==e.base?"当前":"组"),
        BfSelect,i+1,0,st.number==i+1,!bf.busy());
    }
    text(22,371,756,"请检查是否有 AUX 自动切组。切换后请重新读取参数与组名。",17,amber,Center);
    btn(20,401,234,56,"取消",Back);
    btn(266,401,223,56,"恢复原值",BfDelta,0);
    btn(501,401,279,56,"核对切换",BfConfirm,0,0,true,!bf.dirty&&bf.writable()&&st.number!=e.base);
  }
  void profileSummary(){
    const auto& e=st.selected;
    text(44,107,710,e.title,19,white);
    text(44,149,319,Fmt("当前第 %d 组",e.base),19,muted,Center);icon(IC(arrow),380,149,21,dull);
    text(405,149,345,Fmt("切换至第 %d 组",st.number),19,primary,Center);
    text(44,195,712,"将立即切换使用中的配置。核对新组的动力、角速度和电池设置。",17,amber);
  }
