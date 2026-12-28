// SPDX-License-Identifier: GPL-2.0-or-later
  void video(){
    auto& a=bf.b[88];
    if(!a.has(0,11)){requestRow("图传设备",88);return;}
    int bands=bound(a.b(12),0,8),levels=bound(a.b(14),0,8);
    if(!st.sub){
      int t=a.b(0);
      row("设备协议",t==1?"RTC6705":t==3?"SmartAudio":t==4?"Tramp":t==5?"MSP":"未识别",seeOnly,88);
      row("设备状态",a.b(7)?"已就绪":"未就绪",seeOnly,88);
      if(a.b(1)){
        field("频段",88,1,1,"",0,"需就绪的模拟图传和匹配的频率表");
        field("频道",88,2,1,"",0,"需就绪的模拟图传和匹配的频率表");
      }else row("自定义频率",Fmt("%d MHz",a.w(5)),noWire,88);
      field("功率档位",88,3,1,"",0,"需要完整功率表、已就绪的模拟图传和关闭 Pit");
      row("Pit 模式",a.b(4)?"开启":"关闭",noWire,88);
      field("锁定低功率",88,8,1,"",0,"需要完整图传表且 Pit 未开启");vrow("Pit 频率",88,9,2," MHz",noWire);
      actionRow("本机图传表","查看频率",JumpSection,BVtx*10+1);
    }else if(st.sub==1){
      if(!bands||!a.b(11)){requestRow("频率表",88);return;}
      if(st.detail>=0&&st.detail<bands){
        int key=Band1+st.detail;auto& h=bf.b[key];
        actionRow("返回所有频段","返回",ShowDetails);
        if(!vtxBandOK(h,st.detail+1)){requestRow("本频段",key);return;}
        for(int i=1;i<=h.b(4+h.b(1));i++){
          int f=tableFrequency(bf.b,st.detail+1,i);
          auto selected=a.b(1)==st.detail+1&&a.b(2)==i;
          row(Fmt("%c   /   CH %d%s",h.b(h.b(1)+2),i,selected?"   当前":""),f?Fmt("%d MHz",f):Fmt("未设置"),"频率表只读，已校验频道可在设备页更改",key);
        }
      }else{
        for(int i=0;i<bands;i++){
          auto& h=bf.b[Band1+i];
          if(!vtxBandOK(h,i+1)){requestRow(Fmt("频段 %d",i+1),Band1+i);continue;}
          actionRow(Fmt("%d   /   %s",i+1,keyText(h,2,h.b(1)).s),Fmt("%d 个频道",h.b(4+h.b(1))),OpenVtx,i);
        }
        row("修改频率表","需 USB",needUsb);
      }
    }else if(st.sub==2){
      if(!levels){requestRow("功率表",88);return;}
      for(int i=0;i<levels;i++){
        auto& h=bf.b[Power1+i];
        if(h.n<4){requestRow(Fmt("档位 %d",i+1),Power1+i);continue;}
        row(Fmt("档位 %d%s",i+1,i+1==a.b(3)?"  当前":""),Fmt("%s    /   值 %u",keyText(h,4).s,h.w(1)),"以图传表标签为准，数值不一定是 mW",Power1+i);
      }
    }else{
      row("频段数量",Fmt("%d",bands),seeOnly,88);
      vrow("每段频道",88,13);vrow("功率档数",88,14);
      auto& v=bf.b[VtxLive];
      if(v.n)row("设备扩展状态",Fmt("%d B",v.n),seeOnly,VtxLive);
      else requestRow("设备扩展状态",VtxLive);
      actionRow("图传串口","查看端口",JumpSection,BPorts*10);
      actionRow("功率与低功率模式","查看可用档位",JumpSection,BVtx*10);
    }
  }
  static Color ledColor(const Block& colors,int index){
    if(!colors.has(index*4,4))return dull;
    int h=colors.w(index*4)%360;
    const Color tones[]={0xff3838,0xffdf38,0x36ff75,0x40edff,0x4c71ff,0xff68d6,0xff3838};
    auto c=mix(tones[h/60],tones[h/60+1],h%60*255/60);
    return mix(ink,mix(c,white,colors.b(index*4+2)),colors.b(index*4+3));
  }
  bool ledStrip(){
    auto& a=bf.b[48];auto& pal=bf.b[46];int n=a.n>=6&&a.n%4==2?(a.n-2)/4:0;
    auto colorIdx=[&](uint32_t v){return int((v>>(bf.api>=46?22:18))&15);};
    int k=st.sub;
    if(k<=1&&(!n||!a.b(n*4))){requestRow("灯带布局",48,"此飞控未报告高级 LED 布局");return false;}
    if(st.detail>=0&&st.help==OpenLED){
      int i=st.detail;if(i<0||i>=n||!a.d(i*4)){requestRow("灯珠",48);return false;}
      actionRow(Fmt("灯珠 %02d",i+1),"返回",ShowDetails);
      field("横坐标   X",48,i*4,4,"",1);field("纵坐标   Y",48,i*4,4,"",2);
      field("颜色编号",48,i*4,4,"",3);
      row("功能 ID",Fmt("%d",int((a.d(i*4)>>8)&15)),noWire,48);
      row("方向掩码",Fmt("0x%02X",int((a.d(i*4)>>(bf.api>=46?26:22))&63)),noWire,48);
      return false;
    }
    if(!k){
      box(190,125,296,286,panel,14);
      for(int j=0;j<=16;j++){
        box(210+j*16,139,1,256,edge);box(210,139+j*16,256,1,edge);
      }
      int actual=0;
      for(int i=0;i<n&&i<96;i++){
        auto v=a.d(4*i);
        if(!v)continue;
        int x=(v>>4)&15,y=v&15;
        box(212+x*16,141+y*16,13,13,ledColor(pal,colorIdx(v)),4);
        actual++;
      }
      text(505,163,262,"LED 灯带",22,white);
      text(505,207,253,Fmt("%d / %d   个已配置",actual,n),19,primary);
      text(503,247,276,"16 × 16 位置与颜色预览",15,muted);
      btn(503,284,281,49,"编辑已有灯珠",BfGroup,1,0,true,actual>0);
      btn(503,347,281,49,"查看调色板",BfGroup,2);
      return true;
    }
    if(k==1){
      for(int i=0;i<n&&i<96;i++){
        auto v=a.d(4*i);if(!v)continue;
        actionRow(Fmt("灯珠 %02d",i+1),Fmt("X %d   Y %d   /   C%d",int((v>>4)&15),int(v&15),colorIdx(v)),OpenLED,i);
      }
      row("添加或删除灯珠","需 USB",needUsb);
    }else if(k==2){
      if(pal.n!=64){requestRow("调色板",46);return false;}
      if(st.detail>=0&&st.detail<16&&st.help==OpenPalette){
        int i=st.detail;
        actionRow(Fmt("颜色 %d",i),"返回",ShowDetails);
        field("色相",46,i*4,2,"°");field("反向饱和度",46,i*4+2);
        field("亮度",46,i*4+3);
      }else{
        for(int i=0;i<16;i++){
          int x=191+149*(i%4),y=132+69*(i/4);
          box(x,y,141,60,panel,12);
          box(x+13,y+13,35,35,ledColor(pal,i),10);
          text(x+60,y+30,75,Fmt("C %02d",i),17);
          hit(x,y,141,60,BfButton,OpenPalette,i);
        }
        return true;
      }
    }else if(k==3){
      auto& m=bf.b[127];
      if(!m.n||m.n%3)requestRow("模式颜色",127);
      else for(int i=0;i<m.n&&i<240;i+=3)
        field(Fmt("模式 %d   /   方向 %d",m.b(i),m.b(i+1)),127,i+2);
    }else{
      if(bf.api>=46){
        field("灯带亮度",LedOptions,0,1,"%");
        field("彩虹色差",LedOptions,1,2);
        field("彩虹频率",LedOptions,3,2);
      }
      if(n)vrow("LED 配置组",48,n*4+1,1,"",noWire);
      actionRow("LED 功能开关","飞控配置",JumpSection,BConfig*10+1);
    }
    return false;
  }
