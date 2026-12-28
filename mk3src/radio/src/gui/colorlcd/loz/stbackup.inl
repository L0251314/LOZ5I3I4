// SPDX-License-Identifier: GPL-2.0-or-later
// This stores selected settings, never a CLI dump. The radio cannot inject a
// file's commands into the flight controller. Restoring a value requires the
// same manual review and read-back as entering it from the screen.
  struct Snapshot {
    uint8_t data[1024]{};
    uint16_t available=0;
    static constexpr unsigned maxFields=144;
    int count()const{return u16(data+32);}
    void init(const Reader& bf){
      memset(data,0,sizeof(data));
      memcpy(data,"LZC1",4);memcpy(data+4,bf.b[160].p,12);
      data[16]=bf.api;data[17]=bf.status.pid;data[18]=bf.status.rate;data[19]=bf.status.power;
      memcpy(data+20,bf.b[3].p,3);
    }
    bool valid(const Reader& bf)const{
      if(!bf.known||!bf.status.valid||memcmp(data,"LZC1",4)||
         memcmp(data+4,bf.b[160].p,12)||data[16]!=bf.api||data[17]!=bf.status.pid||
         data[18]!=bf.status.rate||data[19]!=bf.status.power||memcmp(data+20,bf.b[3].p,3)||
         count()<1||count()>int(maxFields)||u32(data+1020)!=hashBytes(data,1020))return false;
      for(int i=0;i<count();i++){
        auto p=data+40+i*6;
        if(!allowed(p[0])||(p[2]!=1&&p[2]!=2)||p[3])return false;
      }
      return true;
    }
    static bool allowed(int k){
      switch(k){
        case 32:case 50:case 92:case 94:case 111:case 112:case 125:case 184:return true;
        default:return false;
      }
    }
    void put(int k,int o,int w,int v){
      int i=count();if(i>=int(maxFields)||!allowed(k))return;
      auto p=data+40+i*6;p[0]=k;p[1]=o;p[2]=w;p[3]=0;put16(p+4,v);
      put16(data+32,i+1);
    }
    void seal(uint32_t serial){put32(data+28,serial);put32(data+1020,hashBytes(data,1020));}
    uint32_t serial()const{return u32(data+28);}
  };
  Snapshot stored,nextSnapshot;
  bool hasSnapshot=false,snapshotRead=false;
  void snapPath(char (&path)[52],int slot)const{
    auto uid=hashBytes(bf.b[160].p,12);
    snprintf(path,sizeof(path),"/LOZDATA/F%08lx-%u%u%u-%d.lzc",(unsigned long)uid,
      unsigned(bf.status.pid),unsigned(bf.status.rate),unsigned(bf.status.power),slot);
  }
  void fetchSnapshot(){
    hasSnapshot=false;
    if(!bf.known||!bf.status.valid||!sdMounted())return;
    for(int i=0;i<2;i++){
      char path[52];snapPath(path,i);
      if(disk.read(path,nextSnapshot.data,sizeof(nextSnapshot.data))&&nextSnapshot.valid(bf)&&
         (!hasSnapshot||int32_t(nextSnapshot.serial()-stored.serial())>0)){
        stored=nextSnapshot;hasSnapshot=true;
      }
    }
  }
  int collect(Snapshot* snap){
    if(!bf.known||!bf.status.valid||bf.busy()||bf.uncertain)return 0;
    if(snap)snap->init(bf);
    int count=0;
    const int keys[]={112,94,111,92,32,50,125,184};
    for(int k:keys){
      const auto& a=bf.b[k];
      if((k==112||k==94||k==111||k==92)&&(!a.n||a.state!=Block::OK))return 0;
      for(int j=0;j<a.n&&j<64;j++){
        Param p(k,j);auto r=limits(p,bf.api,a,bf.b);
        if(!r.width||!a.has(j,r.width))continue;
        int v=a.val(j,r.width);
        if(!r.ok(v))continue;
        if(snap)snap->put(k,j,r.width,v);
        count++;
      }
    }
    return count;
  }
  void saveSnapshot(){
    if(bf.busy()||!bf.known||!bf.canQuery()||bf.uncertain){notify("需要完整读取并核对飞控");return;}
    int n=collect(&nextSnapshot);
    if(n<1||n!=nextSnapshot.count()){notify("核心参数不完整，已取消");return;}
    struct gtm t{};gettime(&t);
    put16(nextSnapshot.data+23,int(t.tm_year)+1900);nextSnapshot.data[25]=t.tm_mon+1;
    nextSnapshot.data[26]=t.tm_mday;
    nextSnapshot.seal(hasSnapshot?stored.serial()+1:1);
    char path[52];snapPath(path,nextSnapshot.serial()&1);
    bool wrote=disk.write(path,nextSnapshot.data,sizeof(nextSnapshot.data));
    auto serial=nextSnapshot.serial();fetchSnapshot();
    notify(wrote&&hasSnapshot&&stored.serial()==serial?"配置快照已保存并校验":"保存失败，检查存储卡");
  }
  Fmt settingTitle(int k,int o)const{
    if(k==112&&o<9)return Fmt("%s  %c",axisTitle(o/3),"PID"[o%3]);
    if(k==111){
      if(o==0||o==11||o==12)return Fmt("%s RC Rate",axisTitle(o==0?0:o==11?2:1));
      if(o>=2&&o<=4)return Fmt("%s Rate",axisTitle(o-2));
      if(o==1||o==13||o==10)return Fmt("%s Expo",axisTitle(o==1?0:o==10?2:1));
    }
    if(k==94&&o>=32&&o<=36)return Fmt("%s F",axisTitle((o-32)/2));
    const char* name=k==32?"电池":k==92?"滤波":k==94?"高级 PID":k==111?"Rates":k==50?"RSSI":k==125?"死区":"蜂鸣";
    return Fmt("%s    %d + %d",name,k,o);
  }
  void backupPage(){
    if(st.sub==0){
      int n=collect(nullptr);
      row("本次可保存字段",bf.busy()?Fmt("采集中"):Fmt("%d 项",n),"按飞控 UID、固件和配置组隔离");
      if(hasSnapshot&&stored.valid(bf))row("当前参考",Fmt("%04d-%02d-%02d  /  %d 项",u16(stored.data+23),stored.data[25],stored.data[26],stored.count()),"配置文件保存在 /LOZDATA");
      else row("本地参考","尚未建立","创建当前飞控的第一份比较基准");
      if(n>0)actionRow("保存当前参考","写入遥控器",MakeSnapshot);
      else row("保存当前参考","暂不可用","需要读完 PID、Rates 与滤波");
      actionRow("查看变更","比较数值",CompareSnapshot);
      row("完整备份与恢复","需 USB",needUsb);
      row("当前修改",Fmt("%d 个块未永久保存",bf.dirty),"快照包含当前读回的运行值");
    }else if(st.sub==1){
      if(bf.busy()){row("正在读取","请稍候",seeOnly);return;}
      if(!hasSnapshot||!stored.valid(bf)){row("没有匹配的参考","先保存快照",noApi);actionRow("返回","本地快照",GetBundle);return;}
      int missing=0;
      for(int i=0;i<stored.count();i++){
        auto z=stored.data+40+i*6;int k=z[0],o=z[1],w=z[2],prev=u16(z+4);
        if(!bf.b[k].has(o,w)){missing++;continue;}
        int value=bf.b[k].val(o,w);
        if(value!=prev){
          field(settingTitle(k,o),k,o,w);
          auto& entry=st.list[st.rowCount-1];
          assign(entry.value,Fmt("%d  →  %d",prev,value));
          entry.arg=prev; // compare only; never write on selection
        }
      }
      if(!st.rowCount)row("已比较的字段","数值一致",seeOnly);
      row("未取得的参考项",Fmt("%d",missing),noApi);
      row("数值顺序","参考值 → 当前值","所有值均为 MSP 原始整数");
    }else{
      row("保存位置","/LOZDATA","双份校验的 LZC 配置文件");
      row("涵盖项目","手动可调数值","PID、滤波、Rates、电池及辅助数值");
      row("不包含","整机备份、CLI","非完整备份，不能用于刷机恢复");
      row("跨机型导入","不允许",risky);
      row("恢复单项","逐项检查","对比页点选参数后可手动调整");
    }
  }
  void cliBreakout(const char* title,const char* value,int k,bool comma){
    int number=0;
    do{
      int span=0,split=-1;
      while(value[span]&&span<23){
        if(comma&&value[span]==',')split=span;
        span++;
      }
      if(value[span]&&split>0)span=split;
      if(++number>=80||st.rowCount>=116){row("后续内容","需官方应用",needUsb);return;}
      row(number==1?Fmt("%s",title):Fmt("%s   /   %d",title,number),
          span?Fmt("%.*s",span,value):Fmt("空值"),"参数信息由当前飞控返回，查询不会改值",k);
      value+=span;
      if(comma&&*value==',')value++;
    }while(*value);
  }
  void cliDescribe(){
    const Block& first=bf.b[CustomInfo];
    if(first.n<3){requestRow("参数说明",CustomInfo);return;}
    int written=0;
    for(int i=0;i<4;i++){
      const auto& a=bf.b[i?Info2+i-1:CustomInfo];if(a.n<3)break;
      if(a.w(0)!=first.w(0)||written+a.n-2>2040)break;
      memcpy(st.cliDetail+written,a.p+2,a.n-2);written+=a.n-2;
    }
    st.cliDetail[written]=0;
    bool complete=written==first.w(0);
    char* cursor=st.cliDetail;
    const char* const keys[]={"type","min","max","default","values","minlength","maxlength","length","pgn"};
    const char* const titles[]={"数据类型","最小值","最大值","默认值","可用选项","最短长度","最长长度","数组长度","参数组编号"};
    int fields=0;
    while(*cursor&&fields++<25&&st.rowCount<116){
      char* next=strchr(cursor,'\n');
      if(!next&&!complete)break;
      if(next)*next++=0;
      char* eq=strchr(cursor,'=');
      if(eq){
        *eq=0;
        for(int i=0;i<9;i++)if(!strcmp(cursor,keys[i])){
          cliBreakout(titles[i],eq+1,CustomInfo,i==4);break;
        }
      }
      if(!next)break;
      cursor=next;
    }
    if(!complete)row("参数说明",bf.busy()?"分页读取中":"仅显示完整字段","仅读取前四个回包，过长说明请用官方应用",CustomInfo);
  }
  void cliPage(){
    if(binaryIndex()){binaryIndexPage();return;}
    if(!st.sub){
      if(bf.api>=49){
        actionRow("查询参数名",*bf.cliName?bf.cliName:"点击输入",OpenCLI);
        auto& a=bf.b[CustomGet];
        if(*bf.cliName){
          auto fieldIndex=indexed49(bf.cliName);
          if(fieldIndex&&(requireBlock(fieldIndex)||(!a.n&&bf.b[fieldIndex->key].n))){
            legacyItem(*fieldIndex);
          }else if(a.n){
            int i=int(strlen(bf.cliName))+3;
            int n=bound(int(a.n)-i,0,510);
            memcpy(st.cliDetail,a.p+i,n);st.cliDetail[n]=0;
            if(allowedName(bf.cliName))actionRow("当前值",st.cliDetail,EditSetting,0,CustomGet);
            else cliBreakout("当前值",st.cliDetail,CustomGet,false);
            cliDescribe();
          }else requestRow(bf.cliName,CustomGet);
        }
        actionRow("常用参数","按名称读取",JumpSection,BCli*10+1);
        actionRow("浏览参数库",Fmt("%d 个分类",settingGroupCount),JumpSection,BCli*10+2);
      }else{
        row("单参数查询","需要 API 1.49","该版本没有 MSP2 参数查询接口");
        actionRow("数值查询","PID 与滤波",JumpSection,BPid*10);
      }
      row("命令终端","需 USB",needUsb);
    }else if(st.sub==1){
      for(int i=Cli1;i<=CliLast;i++){
        const auto& a=bf.b[i];auto name=settingName(i);
        if(!a.n){
          if(indexed49(name)&&!bf.busy())actionRow(name,"读取配置块",GetCLI,i);
          else requestRow(name,i);
          continue;
        }
        actionRow(name,keyText(a,strlen(name)+3),GetCLI,i);
      }
    }else{
      settingCatalogPage();
    }
  }
  void maintenance(){
    if(st.index==BFirmware){
      if(st.sub){
        row("刷写固件","需 USB 或 DFU",needUsb);row("进入引导程序","已禁止",risky);
        row("云端构建","需官方应用",needUsb);
        row("串口直通","需 USB",risky);
        actionRow("备份范围","查看说明",JumpSection,BBackups*10+2);
      }else{
        row("固件版本",versionName(bf),seeOnly,3);
        row("协议版本",bf.api?Fmt("MSP 1.%d",bf.api):Fmt("--"),seeOnly,1);
        boardList();
      }
    }else if(st.sub==0){
      auto& a=radio.air;
      row("链路",radio.online()?"CRSF 已连接":"未连接",seeOnly);
      row("链路质量",a.lq>0?Fmt("%d%%",a.lq):Fmt("--"),seeOnly);
      row("下行链路质量",a.downlink>=0?Fmt("%d%%",a.downlink):Fmt("--"),seeOnly);
      row("发送与接收",Fmt("%lu    /    %lu",(unsigned long)bf.io.sent,(unsigned long)bf.io.got),seeOnly);
      row("异常请求",Fmt("%lu",(unsigned long)bf.io.failures),"含超时、拒绝和分包错误");
      row("最近往返",bf.io.got?Fmt("%lu ms",(unsigned long)(bf.io.rtt*10)):Fmt("--"),seeOnly);
      row("超时  /  补读",Fmt("%lu    /    %lu",(unsigned long)bf.timeouts,(unsigned long)bf.retried),"只补读查询，写入和保存不会自动重发");
      row("拒绝  /  分包错误",Fmt("%lu    /    %lu",(unsigned long)bf.refused,(unsigned long)bf.broken),"拒绝通常表示此构建未开放对应命令");
      row("ELRS 回传比例","检查模块设置","Race 1:128 可能超时，请在地面核对回传带宽");
      row("接口状态",bf.message,seeOnly);
      row("唯一标识",bf.known?"有效":"未验证",seeOnly);
      row("未保存配置块",Fmt("%d",bf.dirty),seeOnly);
      row("写入条件",bf.uncertain?"待核对":radio.canWrite()?"链路满足":"链路不足","写入还需锁定、低油门及身份校验");
    }else if(st.sub==1){
      row("无线协议","内部 CRSF","需要接收机支持 MSP 双向遥测");
      row("BF 4.4 / 4.5","MSP 1.45 / 1.46","按协议版本分别解码");
      row("BF 2025.12","MSP 1.47",seeOnly);
      row("BF 2026.6 / 12","MSP 1.48 / 1.49",seeOnly);
      row("其他版本","只识别版本","未知格式禁止发送配置");
      row("当前构建","实验固件","仅经过离线测试，尚未实机验证");
    }else{
      row("建立连接","TELE 键","打开地面站后点连接或刷新");
      row("返回上级","EXIT 键","离开页面时会停止主动查询");
      row("翻页","PAGE 键","也可点左下角的分组按钮");
      row("写入前","拆桨、锁定、低油门",risky);
      row("保存失败","用 USB 核对配置","不要断电重试或直接飞行");
      row("自动调参","未集成","本系统只提供手动调参与核对");
    }
  }
  bool pageContent(){
    switch(st.index){
      case BOverview:if(!st.sub){flightOverview();return true;}general();break;
      case BSetup:general();break;
      case BPorts:case BMav:ports();break;
      case BConfig:configuration();break;
      case BPower:powerPage();break;
      case BPreset:profiles();break;
      case BPid:if(!st.sub){pidMatrix();return true;}if(st.sub==2){rates();return true;}tuning();break;
      case BReceiver:if(!st.sub){channels();return true;}receiver();break;
      case BModes:modes();break;
      case BAdjust:adjustments();break;
      case BFailsafe:failsafe();break;
      case BServos:servos();break;
      case BGps:case BFlightPlan:gpsPage();break;
      case BMotors:motors();break;
      case BOsd:return osd();
      case BVtx:video();break;
      case BLed:return ledStrip();
      case BSensors:if(!st.sub){sensorGraph();return true;}sensorPage();break;
      case BBackups:backupPage();break;
      case BCli:cliPage();break;
      case BFirmware:case BSupport:maintenance();break;
    }
    return false;
  }
