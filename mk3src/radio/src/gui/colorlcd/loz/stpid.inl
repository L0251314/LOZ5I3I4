// SPDX-License-Identifier: GPL-2.0-or-later
  void pidMatrix(){
    auto& p=bf.b[112];auto& advanced=bf.b[94];
    const char* title[]={"P","I","D","D Max","F"};
    bool newD=bf.api>=47;
    text(205,145,95,Fmt("PID  %d",bf.status.pid+1),19,white);
    for(int j=0;j<5;j++)text(303+96*j,145,91,title[j],17,muted,Center);
    Color axis[]={0xe24761,0x49c747,0x477ac7};
    for(int i=0;i<3;i++){
      int y=166+i*57;
      box(195,y,4,46,axis[i],2);text(211,y+23,90,axisTitle(i),17,axis[i]);
      for(int j=0;j<5;j++){
        int x=303+96*j;
        int index=st.rowCount;
        int k=112,o=i*3+j,w=1;
        if(j==4){k=94;o=32+i*2;w=2;}
        if(j==2||j==3){
          if((j==2)==newD)o=i*3+2;
          else {k=94;o=39+i;}
        }
        field(Fmt("%s   /   %s",axisTitle(i),title[j]),k,o,w);
        auto& e=st.list[index];
        if(j==2||j==3){
          if(p.n!=15||advanced.n!=61)e.range=Limits();
          else if(e.range.width){
            int alt=advanced.b(39+i),normal=p.b(i*3+2);
            if(j==2){
              int high=newD?alt:normal;
              if(high>0)e.range.hi=high;
            }else if(alt>0)e.range.lo=newD?normal:alt;
          }
        }
        bool edit=!(*reasonFor(e));
        bool missing=!bf.b[k].has(o,w);
        box(x,y,89,47,classicBf?0x191919:edit?shade():panel,8);
        if(classicBf)rim(x,y,89,47,edit?0x464646:edge,8);
        text(x+3,y+23,83,missing?"--":e.value,19,edit?(classicBf?white:primary):dull,Center);
        hit(x,y,89,47,BfEntry,index);
      }
    }
    auto& n=bf.b[PidTitle];
    text(197,356,437,Fmt("%s    /    %s",n.b(1)?keyText(n,2).s:"当前配置组",newD?"D 与 D Max":"D Min 与 D 上限"),15,muted);
    text(195,392,586,bf.busy()?"正在读取":!bf.writable()||!radio.canWrite()?"只读，检查连接与写入条件":"点选数值手动修改，写入前会再次读取并核对原值",15,muted);
    btn(650,340,132,44,"配置组",BfPage,BPreset,1);
  }
  void rates(){
    auto& a=bf.b[111];
    auto rt=a.b(22);
    const char* names[]={"Betaflight","Raceflight","KISS","Actual","Quick"};
    if(!a.has(0,23)||rt>4){
      requestRow("Rates 类型",111);listRows();return;
    }
    if(st.detail>=0){
      field("Rates 算法",111,22);
      for(int k=0;k<3;k++){
        field(Fmt("%s   /   RC Rate",axisTitle(k)),111,axisRc(k));
        field(Fmt("%s   /   Rate",axisTitle(k)),111,2+k);
        field(Fmt("%s   /   Expo",axisTitle(k)),111,axisExpo(k));
        field(Fmt("%s   /   限幅",axisTitle(k)),111,16+k*2,2," °/s");
      }
      listRows();return;
    }
    int ax=bound(st.curve,0,2);
    box(190,126,303,280,panel,15);
    text(206,147,263,Fmt("%s    /    Rate %d",names[rt],bf.status.rate+1),17);
    int topRate=int(rateCurve(a,ax,1)+.5f);
    text(208,181,270,Fmt("%d °/s",topRate),26,primary);
    int x=213,y=330,w=251,h=113;
    for(int i=0;i<5;i++){
      box(x+i*w/4,y-h,1,h,edge);box(x,y-i*h/4,w,1,edge);
    }
    int v=y;
    for(int i=1;i<=36;i++){
      int next=y-int(rateCurve(a,ax,float(i)/36)*h/(topRate?topRate:1));
      line(x+(i-1)*w/36,v,x+i*w/36,next,primary,3);v=next;
    }
    text(207,347,271,rt==4?"Quick 曲线为估算值":"摇杆量  0 – 100%   /   角速度",13,dull);
    for(int i=0;i<3;i++)btn(204+i*93,364,88,34,axisTitle(i),BfChoice,4,i,i==ax);
    field(rt==3?"中心灵敏度":"RC Rate",111,axisRc(ax));
    field(rt==3||rt==4?"最大角速度":"Rate",111,2+ax);
    field("Expo",111,axisExpo(ax));
    field("角速度限幅",111,16+ax*2,2," °/s");
    for(int i=0;i<4;i++){
      auto& e=st.list[i];int yy=126+i*56;
      box(503,yy,283,50,panel,11);
      text(513,yy+25,126,e.title,15,muted);
      text(637,yy+25,120,e.value,17,white,Right);
      bool edit=!*reasonFor(e);
      icon(edit?IC(edit):IC(lock),771,yy+25,18,edit?primary:dull);
      hit(503,yy,283,50,BfEntry,i);
    }
    btn(503,358,283,48,"三轴参数列表",BfButton,ShowRates);
  }
  void tuning(){
    auto s=st.sub;
    if(s==1){
      field("反重力增益",94,21,2);field("I 项旋转",94,25);field("I 项放松",94,27);
      field("放松参考",94,28);field("I 项截止频率",94,46,1," Hz");field("油门增强",94,30);
      field("前馈过渡",94,8,1,"%");field("前馈平均",94,50);
      field("前馈平滑",94,51);field("前馈增强",94,52);field("前馈速率上限",94,53,1,"%");
      field("前馈抖动抑制",94,54);
      field(bf.api<47?"D Min 增益":"D Max 增益",94,42);
      field(bf.api<47?"D Min 提前量":"D Max 提前量",94,43);
      field("动态怠速",94,49);field("压降补偿",94,55,1,"%");field("推力线性化",94,56,1,"%");
      field("电机输出限制",94,47,1,"%");
      field("TPA 模式",94,57);field("TPA 强度",94,58,1,"%");field("TPA 断点",94,59,2," us");
      field("横滚俯仰加速度限制",94,13,2);field("偏航加速度限制",94,15,2);
      field("自稳角度限制",94,17,1,"°");field("Acro 训练角度",94,31,1,"°");
      vrow("自动切组电芯数",94,48,1,"",risky,0,true);
      if(bf.api<=46){vrow("积分偏航",94,44);vrow("积分偏航放松",94,45);}
      field(bf.api==45?"ANGLE   /   强度":"ANGLE   /   P",112,9);field("HORIZON   /   强度",112,10);
      field(bf.api==45?"HORIZON   /   过渡":"HORIZON   /   限制",112,11);field("磁力计   /   P",112,12);
    }else if(s==3){
      field("油门中点",111,6,1,"%");field("油门 Expo",111,7,1,"%");
      if(bf.api>=47)field("悬停油门",111,23,1,"%");
      field("油门限制类型",111,14);field("油门限制",111,15,1,"%");
      actionRow("TPA 与动态怠速","查看高级参数",JumpSection,BPid*10+1);
    }else if(s==4){
      field("陀螺仪低通 1 类型",92,24);field("陀螺仪低通 1",92,20,2," Hz");
      field("陀螺仪动态下限",92,29,2," Hz");field("陀螺仪动态上限",92,31,2," Hz");
      field("陀螺仪低通 2 类型",92,25);field("陀螺仪低通 2",92,22,2," Hz");
      field("D 项低通 1 类型",92,17);field("D 项低通 1",92,1,2," Hz");
      field("D 项动态下限",92,33,2," Hz");field("D 项动态上限",92,35,2," Hz");
      field("D 项低通 2 类型",92,28);field("D 项低通 2",92,26,2," Hz");
      field("D 项动态 Expo",92,47);field("偏航低通",92,3,2," Hz");
      field("陀螺仪陷波 1 中心",92,5,2," Hz");field("陀螺仪陷波 1 截止",92,7,2," Hz");
      field("陀螺仪陷波 2 中心",92,13,2," Hz");field("陀螺仪陷波 2 截止",92,15,2," Hz");
      field("D 项陷波中心",92,9,2," Hz");field("D 项陷波截止",92,11,2," Hz");
      field("动态陷波数量",92,48);field("动态陷波 Q",92,39,2);
      field("动态陷波下限",92,41,2," Hz");field("动态陷波上限",92,45,2," Hz");
      field("RPM 谐波数量",92,43);field("RPM 最低频率",92,44,1," Hz");
      vrow("硬件低通",92,18);
      if(bf.api>=48){
        field("RPM 渐入范围",92,49,2," Hz");field("RPM Q",92,51,2);
        for(int i=0;i<3;i++)field(Fmt("RPM 谐波 %d 权重",i+1),92,53+i,1,"%");
      }
    }else if(s==5){
      auto& z=bf.b[140];
      if(z.n!=53){requestRow("简化调参系数",140);return;}
      const char* n[]={"调参模式","主倍率","俯仰与横滚比例","I 增益","D 增益","PI 增益",bf.api<47?"D Min":"D Max","前馈增益","俯仰 PI"};
      for(int i=0;i<9;i++)vrow(n[i],140,i,1,i?"%":"",noWire);
      vrow("简化 D 项滤波",140,17);vrow("D 项滤波倍率",140,18,1,"%");
      vrow("简化陀螺滤波",140,35);vrow("陀螺滤波倍率",140,36,1,"%");
      auto& v=bf.b[145];
      if(v.n==3)for(int i=0;i<3;i++)row(i==0?"PID 系数一致":i==1?"陀螺滤波一致":"D 项滤波一致",v.b(i)?"是":"否",seeOnly,145);
    }
  }
