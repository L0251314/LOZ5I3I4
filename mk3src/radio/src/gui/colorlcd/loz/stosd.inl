// SPDX-License-Identifier: GPL-2.0-or-later
  static bool allowedItem(int i){
    return i>=0&&i<int(sizeof(osdItems)/sizeof(*osdItems))&&*osdItems[i];
  }
  struct Canvas {
    int l,t,w,h,cols,rows;
    bool valid()const{return cols>=10&&cols<=64&&rows>=5&&rows<=32;}
    int px(int x)const{return l+(2*x+1)*w/(2*cols);}
    int py(int y)const{return t+(2*y+1)*h/(2*rows);}
    int column(int x)const{return bound((x-l)*cols/w,0,cols-1);}
    int rowAt(int y)const{return bound((y-t)*rows/h,0,rows-1);}
    bool pointer(int& x,int& y)const{
      auto dev=lv_indev_get_act();
      if(!dev||lv_indev_get_type(dev)!=LV_INDEV_TYPE_POINTER)return false;
      lv_point_t p;lv_indev_get_point(dev,&p);
      x=p.x;y=p.y;return x>=l&&y>=t&&x<l+w&&y<t+h;
    }
  };
  Canvas osdCanvas(bool big)const{
    auto& a=bf.b[189];
    return big?Canvas{32,97,482,266,a.b(0),a.b(1)}:
               Canvas{199,155,375,213,a.b(0),a.b(1)};
  }
  static const char* iconTag(int k){
    switch(k){
      case 0:return "RSSI";case 1:return "VBAT";case 2:return "+";case 3:return "A/H";
      case 5:return "T1";case 6:return "T2";case 7:return "MODE";case 8:return "FC";
      case 9:return "THR";case 10:return "VTX";case 11:return "A";case 12:return "mAh";
      case 13:return "SPD";case 14:return "SAT";case 15:return "ALT";case 21:return "WARN";
      case 22:return "CELL";case 28:return "%";case 31:return "HOME";case 32:return "HDG";
      case 46:return "LQ";case 47:return "DIST";case 50:return "NAME";case 55:return "dBm";
      case 65:return "SNR";default:return nullptr;
    }
  }
  void osdGrid(const Canvas& c,const OsdInfo& info,bool edit){
    if(!c.valid())return;
    auto& a=bf.b[84];
    int slot=bound(st.profile,0,info.profiles-1);
    box(c.l,c.t,c.w,c.h,ink,7);
    for(int i=0;i<=c.cols;i++){
      bool major=(i%5==0);
      box(c.l+c.w*i/c.cols,c.t,1,c.h,edge,0,major?150:65);
    }
    for(int i=0;i<=c.rows;i++){
      bool major=(i%5==0);
      box(c.l,c.t+c.h*i/c.rows,c.w,1,edge,0,major?150:65);
    }
    int tags=0;
    // Fixed upper bound includes an HD canvas with all 99 anchors visible.
    // The label is a locator only. No values are fabricated for the overlay.
    for(int i=0;i<info.items&&i<99;i++){
      int word=a.w(10+i*2);
      if(!allowedItem(i)||!(word&(1<<(11+slot)))||i==st.element)continue;
      int x=osdX(word),y=osdY(word);
      if(x>=c.cols||y>=c.rows)continue;
      int px=c.px(x),py=c.py(y);
      box(px-2,py-2,5,5,muted,2);
      auto tag=iconTag(i);
      if(!tag||tags>=24)continue;
      tags++;
      int width=tw(tag,13)+3;
      int tx=px+7+width>c.l+c.w?px-7-width:px+7;
      text(tx,py,width,tag,13,edit?dull:muted);
    }
    if(!allowedItem(st.element)||st.element>=info.items)return;
    int word=a.w(10+2*st.element);
    int x=edit?(st.number&63):osdX(word),y=edit?(st.number>>6):osdY(word);
    if(x>=c.cols||y>=c.rows)return;
    int px=c.px(x),py=c.py(y);
    if(edit){
      line(c.l,py,c.l+c.w,py,primary,1,128);
      line(px,c.t,px,c.t+c.h,primary,1,128);
      if(st.number!=st.selected.base){
        int ox=c.px(osdX(word)),oy=c.py(osdY(word));
        rim(ox-4,oy-4,9,9,amber,4,2);
      }
    }
    box(px-4,py-4,9,9,primary,4);rim(px-9,py-9,19,19,primary,10,2);
    auto title=osdItems[st.element];
    int width=tw(title,15)+18;
    int tx=px+13+width>c.l+c.w?px-13-width:px+13;
    int ty=bound(py,c.t+9,c.t+c.h-9);
    box(tx,ty-12,width,24,shade(),7);
    text(tx+2,ty,width-4,title,15,primary,Center);
  }
  void osdSelect(){
    auto c=osdCanvas(false);OsdInfo info;auto& a=bf.b[84];
    int x=0,y=0;
    if(!c.valid()||!info.parse(a)||!c.pointer(x,y)||st.profile<0||st.profile>=info.profiles)return;
    int best=100000,sel=-1;
    for(int i=0;i<info.items&&i<99;i++){
      int v=a.w(10+i*2);
      if(!allowedItem(i)||!(v&(1<<(11+st.profile)))||osdX(v)>=c.cols||osdY(v)>=c.rows)continue;
      int dx=x-c.px(osdX(v)),dy=y-c.py(osdY(v));
      int distance=dx*dx+dy*dy;
      if(distance<best){best=distance;sel=i;}
    }
    if(sel>=0)st.element=sel;
  }
  void osdTarget(int delta){
    auto c=osdCanvas(true);
    if(!c.valid()||st.selected.p.key!=84||st.selected.p.part!=7||page!=StationEdit)return;
    int x=st.number&63,y=st.number>>6;
    if(delta==0){
      int px=0,py=0;if(!c.pointer(px,py))return;
      x=c.column(px);y=c.rowAt(py);
    }else if(delta==-1||delta==1)x+=delta;
    else if(delta==-64||delta==64)y+=delta/64;
    st.number=bound(x,0,c.cols-1)+64*bound(y,0,c.rows-1);
  }
  void osdPlace(){
    auto c=osdCanvas(true);OsdInfo info;
    top("移动 OSD 元素","点选位置，再用方向键微调");
    if(!c.valid()||!info.parse(bf.b[84])||!allowedItem(st.element)||st.element>=info.items){
      text(30,221,740,"画布或飞控状态已失效，请返回重新读取",19,amber,Center);
      btn(30,390,740,60,"返回",Back);return;
    }
    box(20,81,506,298,panel,15);osdGrid(c,info,true);
    hit(c.l,c.t,c.w,c.h,BfChoice,8,0);
    text(535,105,246,osdItems[st.element],19,white,Center);
    text(535,142,246,display(st.selected,st.number),19,primary,Center);
    btn(620,174,77,51,"上",BfChoice,8,-64);
    btn(536,231,76,51,"左",BfChoice,8,-1);
    btn(620,231,77,51,"复位",BfDelta,0);
    btn(705,231,76,51,"右",BfChoice,8,1);
    btn(620,288,77,51,"下",BfChoice,8,64);
    text(535,364,245,Fmt("原位置   %d , %d",st.selected.base&63,st.selected.base>>6),15,amber,Center);
    btn(20,400,224,55,"取消修改",Back);
    text(249,428,209,Fmt("%d × %d    /    本地预览",c.cols,c.rows),15,muted,Center);
    btn(471,400,307,55,"核对新位置",BfConfirm,0,0,true,st.number!=st.selected.base&&bf.writable());
  }
  bool osdMap(const OsdInfo& info){
    auto& a=bf.b[84];auto& canvas=bf.b[189];
    const int cols=canvas.b(0),rows=canvas.b(1);
    if(canvas.n!=2||cols<10||cols>64||rows<5||rows>32){
      requestRow("画布尺寸",189,"飞控未提供有效画布，无法定位元素");
      actionRow("查看元素","位置列表",JumpSection,BOsd*10+1);return false;
    }
    if(st.profile<0||st.profile>=info.profiles)st.profile=info.profile-1;
    int mask=1<<(11+st.profile);
    int active[100],n=0;
    for(int i=0;i<info.items&&i<99;i++)if(allowedItem(i)&&a.w(10+i*2)&mask)active[n++]=i;
    int j=0;
    for(int i=0;i<n;i++)if(st.element==active[i])j=i;
    if(n)st.element=active[j];
    auto c=osdCanvas(false);
    box(c.l-9,c.t-23,c.w+18,c.h+65,panel,13);
    if(!n)st.element=-1;
    osdGrid(c,info,false);
    if(n)hit(c.l,c.t,c.w,c.h,BfChoice,7);
    text(204,390,355,Fmt("%d × %d     /     %d 个锚点     /     点选元素",cols,rows,n),15,muted,Center);
    text(597,146,189,"预览配置组",15,muted);
    for(int i=0;i<info.profiles;i++)btn(597+i*62,165,56,41,Fmt("%d",i+1),BfChoice,2,i,st.profile==i);
    if(n){
      int word=a.w(10+2*st.element);
      text(594,239,190,osdItems[st.element],19,white,Center);
      text(595,269,190,Fmt("X %d     /     Y %d",osdX(word),osdY(word)),17,primary,Center);
      ibtn(595,294,52,42,IC(prev),BfChoice,6,active[(j+n-1)%n]);
      text(648,315,75,Fmt("%d / %d",j+1,n),15,muted,Center);
      ibtn(728,294,52,42,IC(next),BfChoice,6,active[(j+1)%n]);
      int k=st.rowCount;
      field(Fmt("移动   /   %s",osdItems[st.element]),84,10+2*st.element,2,"",7,"此元素的位置超出已验证范围");
      bool available=!*reasonFor(st.list[k]);
      btn(597,357,87,47,available?"移动":"只读",BfEntry,k,0,available);
      btn(692,357,89,47,"显示",BfButton,OpenOSD,st.element);
    }else{
      text(597,258,182,"没有可见元素",17,muted,Center);
      btn(598,357,183,47,"选择元素",BfGroup,1);
    }
    return true;
  }
  bool osd(){
    auto& a=bf.b[84];OsdInfo info;
    if(!info.parse(a)){
      requestRow("OSD 配置",84,"OSD 未启用或飞控返回的结构不可识别");
      return false;
    }
    if(st.detail>=0){
      int i=st.detail;
      if(!allowedItem(i)||i>=info.items){row("元素已失效","重新读取",noApi);return false;}
      int o=10+i*2;
      actionRow(osdItems[i],"返回",ShowDetails);
      field("横坐标   X",84,o,2,"",1);
      field("纵坐标   Y",84,o,2,"",2);
      for(int p=0;p<info.profiles;p++)field(Fmt("配置组 %d 显示",p+1),84,o,2,"",3+p);
      return false;
    }
    if(!st.sub)return osdMap(info);
    if(st.sub==1){
      for(int i=0;i<info.items&&i<99;i++){
        if(!allowedItem(i))continue;
        int v=a.w(10+2*i);bool enabled=v&(1<<(info.profile+10));
        actionRow(osdItems[i],Fmt("%s    X %d   Y %d",enabled?"显示":"隐藏",osdX(v),osdY(v)),OpenOSD,i,84);
      }
    }else if(st.sub==2){
      auto& w=bf.b[OsdWarning];
      if(w.n==2+w.b(1))row("当前警告",w.b(1)?keyText(w,2):Fmt("无"),seeOnly,OsdWarning);
      else requestRow("当前警告",OsdWarning);
      field("RSSI 阈值",84,3,1,"%",8);field("容量阈值",84,4,2," mAh",8);
      field("高度阈值",84,8,2,a.b(2)==1?" m":" ft",8);
      if(bf.api>=46)field("链路质量阈值",84,info.tail+5,2,"%",12);
      if(bf.api>=47)field("信号阈值",84,info.tail+7,2," dBm",12);
      const char* warnings[]={"解锁限制","电池未充满","低电压","严重低电压","蜂鸣器提示","反乌龟模式","电调故障","核心温度",
        "失控保护","弹射起飞","GPS 救援不可用","GPS 救援失败","RSSI","链路质量","RSSI dBm","容量","信噪比","负载","定点失败","自动驾驶退出"};
      int n=bound(a.b(info.alerts+2),0,20);
      for(int i=0;i<n;i++)field(warnings[i],84,info.alerts+3,4,"",32+i,"关键警告或扩展表受保护");
    }else if(st.sub==3){
      for(int i=0;i<info.stats&&i<31;i++)if(*osdStats[i])field(osdStats[i],84,info.statsAt+1+i,1,"",6);
    }else{
      const char* video[]={"AUTO","PAL","NTSC","HD"};
      row("视频制式",a.b(1)<4?video[a.b(1)]:"其他",noWire,84);
      field("当前 OSD 配置组",84,info.tail+1,1,"",12);
      if(bf.b[189].n==2)row("画布",Fmt("%d × %d",bf.b[189].b(0),bf.b[189].b(1)),noWire,189);
      field("单位制",84,2,1,"",8);
      for(int i=0;i<info.timers;i++){
        const int offset=info.timerAt+1+2*i;
        field(Fmt("计时器 %d   /   计时方式",i+1),84,offset,2,"",9);
        field(Fmt("计时器 %d   /   精度",i+1),84,offset,2,"",10);
        field(Fmt("计时器 %d   /   提示",i+1),84,offset,2," min",11);
      }
      field("摇杆叠加模式",84,info.tail+2,1,"",12);field("相机框宽度",84,info.tail+3,1,"",12);field("相机框高度",84,info.tail+4,1,"",12);
      row("OSD 字体上传","需 USB",needUsb);
    }
    return false;
  }
