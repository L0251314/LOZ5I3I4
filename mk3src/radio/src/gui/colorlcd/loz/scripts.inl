// SPDX-License-Identifier: GPL-2.0-or-later
// Keep filesystem walks outside the mixer and cap foreground work per timer tick.
  struct Tool {
    char file[96]{},title[63]{};
    uint8_t order=0;
  };
  Tool tools[96];
  DIR toolDir{};
  bool scanning=false,tooMany=false,skipped=false,toolError=false;
  int toolCount=0,toolPage=0,toolSelected=-1;
  void closeDir(){
    if(scanning)f_closedir(&toolDir);
    scanning=false;
  }
  void startDir(){
    closeDir();tooMany=skipped=toolError=false;toolCount=toolPage=0;toolSelected=-1;
#if defined(LUA)
    scanning=sdMounted()&&f_opendir(&toolDir,SCRIPTS_TOOLS_PATH)==FR_OK;
#else
    scanning=false;
#endif
    changed=true;
  }
  bool isFavorite(const Tool& t)const{
    return *prefs.favorite&&!strcmp(prefs.favorite,t.file);
  }
  void orderTools(){
    for(int i=0;i<toolCount;i++){
      auto& t=tools[i];
      t.order=isFavorite(t)?0:(!strncasecmp("elrs",t.file,4)||!strncasecmp("expresslrs",t.file,10))?1:2;
      Tool cur=t;int j=i;
      for(;j>0;j--){
        auto& a=tools[j-1];
        if(a.order<cur.order||(a.order==cur.order&&strcasecmp(a.title,cur.title)<=0))break;
        tools[j]=a;
      }
      tools[j]=cur;
    }
  }
  bool toolPath(const Tool& t,char* path,unsigned n)const{
    int len=snprintf(path,n,"%s/%s",SCRIPTS_TOOLS_PATH,t.file);
    return len>0&&unsigned(len)<n&&len<=FF_MAX_LFN;
  }
  void scanStep(){
#if defined(LUA)
    if(!scanning)return;
    FILINFO f{};
    for(int each=0;each<3;each++){
      FRESULT fr=f_readdir(&toolDir,&f);
      if(fr!=FR_OK||!*f.fname||toolCount==96){
        tooMany=toolCount==96&&fr==FR_OK&&*f.fname;toolError=fr!=FR_OK;
        closeDir();orderTools();changed=true;return;
      }
      if((f.fattrib&(AM_HID|AM_SYS))||f.fname[0]=='.'||strchr(f.fname,'/')||strchr(f.fname,'\\'))continue;
      bool dir=f.fattrib&AM_DIR;
      Tool t{};
      if(strlen(f.fname)+(dir?9:0)>=sizeof(t.file)){skipped=true;continue;}
      strcpy(t.file,f.fname);
      char path[FF_MAX_LFN+1];
      if(dir){
        strcat(t.file,".lua");
        if(toolPath(t,path,sizeof(path))&&f_stat(path,nullptr)==FR_OK)continue;
        strcpy(t.file,f.fname);strcat(t.file,"/main.lua");
      }
      if(!toolPath(t,path,sizeof(path))||!isRadioScriptTool(path)||(dir&&f_stat(path,nullptr)!=FR_OK))continue;
      char title[RADIO_TOOL_NAME_MAXLEN+1]{};
      bool tagged=readToolName(title,path);
      title[RADIO_TOOL_NAME_MAXLEN]=0;
      if(!tagged&&!dir){auto e=strrchr(f.fname,'.');if(e)*e=0;}
      snprintf(t.title,sizeof(t.title),"%.*s",int(sizeof(t.title)-1),tagged&&*title?title:f.fname);
      tools[toolCount++]=t;
      changed=true;
      break; // at most one script header per pass
    }
#endif
  }
  void scripts(){
    top("脚本中心",scanning?"正在扫描工具目录":Fmt("%d 个工具   /   SCRIPTS/TOOLS",toolCount).s,false);
    int pages=(toolCount+4)/5;
    if(!toolCount){
      box(19,80,477,306,panel,18);
      icon(IC(scripts),257,147,30,primary);
      text(30,196,450,scanning?"正在读取脚本":toolError?"存储读取失败":"暂未发现脚本",22,white,Center);
      text(29,238,450,"将可信的工具放在 /SCRIPTS/TOOLS",17,muted,Center);
      text(29,269,450,"支持单个 .lua 文件或目录下的 main.lua",15,muted,Center);
      btn(135,307,242,52,"重新扫描",ScriptAction,0);
    }else{
      for(int i=0;i<5;i++){
        int k=toolPage*5+i;if(k>=toolCount)break;
        auto& t=tools[k];int y=78+i*54;
        box(20,y,478,49,panel,11);
        bool pin=isFavorite(t);
        icon(t.order==1?IC(antenna):IC(code),46,y+24,24,primary);
        text(68,y+24,307,t.title,17,white);
        icon(IC(play),394,y+24,18,muted);
        hit(21,y,396,49,ScriptAction,3,k);
        box(425,y+7,1,35,edge);
        icon(IC(star),462,y+24,24,pin?primary:dull);
        hit(432,y,64,49,ScriptAction,4,k);
      }
      ibtn(20,353,63,42,IC(prev),ScriptAction,1,0,true,toolPage>0);
      text(89,373,105,Fmt("%d  /  %d",toolPage+1,pages),17,muted,Center);
      ibtn(203,353,63,42,IC(next),ScriptAction,2,0,true,toolPage+1<pages);
      btn(276,353,222,42,tooMany||skipped?"部分文件请用原生工具":"重新扫描",tooMany||skipped?Native:ScriptAction,tooMany||skipped?int(QM_TOOLS_APPS):0);
    }
    static const MenuItem items[]={
      {IC(scripts),"模型脚本","分配输入和脚本参数",Native,QM_MODEL_SCRIPTS},
      {IC(folder),"文件管理","查看脚本和资源文件",Native,QM_TOOLS_STORAGE},
      {IC(tools),"原生工具","查看全部工具与应用",Native,QM_TOOLS_APPS},
      {IC(star),"特殊功能","为脚本分配开关",Native,QM_MODEL_SF}};
    for(int i=0;i<4;i++)menuItem(512,78+i*81,268,73,items[i]);
  }
  void scriptLaunch(){
    top("运行脚本","EdgeTX   /   Lua");
    if(toolSelected<0||toolSelected>=toolCount){text(30,192,700,"工具不再可用",22);return;}
    auto& t=tools[toolSelected];
    box(23,93,754,186,panel,19);
    icon(IC(scripts),84,150,30,primary);
    text(128,145,592,t.title,26);
    text(128,195,607,Fmt("%s/%s",SCRIPTS_TOOLS_PATH,t.file),17,muted);
    text(39,321,726,"只运行可信脚本。执行期间，LOZ5I3I4 会停止飞控查询。",17,amber,Center);
    btn(67,371,297,59,"返回",Back);
    btn(388,371,339,59,"启动工具",ScriptAction,5,0,true);
  }
  void scriptAction(int a,int b){
    if(a==0)startDir();
    if(a==1&&toolPage>0)toolPage--;
    if(a==2&&(toolPage+1)*5<toolCount)toolPage++;
    if((a==3||a==4)&&(b<0||b>=toolCount||scanning))return;
    if(a==3){toolSelected=b;go(Launcher);}
    if(a==4){
      auto& t=tools[b];
      if(isFavorite(t))prefs.favorite[0]=0;
      else{
        if(strlen(t.file)>=sizeof(prefs.favorite)){notify("文件名太长，请先缩短名称");return;}
        strcpy(prefs.favorite,t.file);
      }
      // Starring a tool must not persist an uncommitted color/layout preview.
      auto current=user.data;memcpy(current.favorite,prefs.favorite,sizeof(current.favorite));
      notify(user.save(current)?*prefs.favorite?"已置顶脚本":"已取消置顶":"暂时保存，存储不可用");
      orderTools();toolPage=0;
    }
#if defined(LUA)
    if(a==5&&toolSelected>=0&&toolSelected<toolCount){
      char path[FF_MAX_LFN+1];
      if(!toolPath(tools[toolSelected],path,sizeof(path))||f_stat(path,nullptr)!=FR_OK){notify("脚本文件已移动");return;}
      char dir[FF_MAX_LFN+1];strcpy(dir,path);char* slash=strrchr(dir,'/');
      if(!slash)return;
      *slash=0;
      if(etxChdir(dir)!=FR_OK){notify("无法打开工具目录");return;}
      bf.stop();go(ScriptHub);
      luaExecStandalone(path);
    }
#endif
  }
