// SPDX-License-Identifier: GPL-2.0-or-later
#include "loz.h"
#include <math.h>
#include "loz_msp.h"
#include "loz_prefs.h"
#include "rates.h"
#include <stdarg.h>
#include <initializer_list>
#include "loz_link.h"
#include "station_tx.h"
#include "edgetx.h"
#include "etx_lv_theme.h"
#include "lib_file.h"
#if defined(LUA)
#include "lua/lua_api.h"
#include "standalone_lua.h"
#endif
#include "button.h"
#include "layer.h"
#include "quick_menu.h"
#include "view_main.h"
#include "hal/adc_driver.h"
#include "hal/audio_driver.h"
#include "telemetry/crossfire.h"
#include "ff.h"
#include "timers.h"
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
#include "startup_shutdown.h"
#endif

namespace loz {
static_assert(LCD_W==800 && LCD_H==480,"LOZ5I3I4 requires the MK3 panel");
Inbox replies;
AirInbox airInbox;
StationTx stationTx;
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
int mockPowerStep();
int mockSession();
bool mockOnline();
void mockAir(uint32_t tick);
bool mockSend(const uint8_t*,uint8_t);
#endif

#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
static bool simulation(){return mockOnline();}
#else
static bool simulation(){return false;}
#endif
#include "view.inl"

struct Sd {
  FIL file{};
  bool read(const char* path,void* dst,unsigned n){
    if(!sdMounted()||f_open(&file,path,FA_READ)!=FR_OK)return false;
    UINT done=0;
    bool ok=f_size(&file)==n&&f_read(&file,dst,n,&done)==FR_OK&&done==n;
    return f_close(&file)==FR_OK&&ok;
  }
  bool write(const char* path,const void* data,unsigned n){
    if(!sdMounted())return false;
    auto r=f_mkdir("/LOZDATA");
    if((r!=FR_OK&&r!=FR_EXIST)||f_open(&file,path,FA_WRITE|FA_CREATE_ALWAYS)!=FR_OK)return false;
    UINT done=0;
    bool ok=f_write(&file,data,n,&done)==FR_OK&&done==n;
    return f_close(&file)==FR_OK&&ok;
  }
};
static Sd disk;
static Records<Sd> user(disk);
const void* modelThumbnail(const char* filename){
  // Called only by the standard incremental model image loader, never in
  // a paint event. Use compiled-in alpha thumbnails, no new image buffers.
  Records<Sd> selection(disk);
  if(filename&&*filename)selection.load(filename);
  return minis[bound(selection.data.body,0,3)];
}
static void palette(int code,bool native){
  radioColor=accents[bound(code,0,accentCount-1)];
  if(!native)return;
  auto p=RGB((radioColor>>16)&255,(radioColor>>8)&255,radioColor&255);
  lcdColorTable[COLOR_THEME_FOCUS_INDEX]=code?p:RGB(255,125,63);
  lcdColorTable[COLOR_THEME_ACTIVE_INDEX]=code?p:RGB(255,194,61);
  lcdColorTable[COLOR_THEME_EDIT_INDEX]=code?p:RGB(67,223,176);
  if(styles)styles->applyColors();
}
static bool internalCrsf(){
  return moduleState[INTERNAL_MODULE].protocol==PROTOCOL_CHANNELS_CROSSFIRE;
}
class RadioPort:public Port{
  uint32_t ticket=0;
public:
  int txState()const override{return stationTx.state(ticket);}
  void cancelPending()override{stationTx.cancel(ticket);ticket=0;}
  AirStats air;
  void updateAir(uint32_t now){
    bool enabled=internalCrsf()&&TELEMETRY_STREAMING();
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
    if(mockOnline()){enabled=true;mockAir(now);}
#endif
    air.update(airInbox,now,enabled);
  }
  bool groundAllowed()const override{
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
    if(mockOnline())return true;
#endif
    return stationTx.allowed(get_tmr10ms()) && strcmp(air.mode,"!FS!") &&
      moduleState[INTERNAL_MODULE].mode==MODULE_MODE_NORMAL;
  }
  bool canWrite()override{
    return online()&&groundAllowed()&&air.lq>=90&&get_tmr10ms()-air.linkTime<=50&&strcmp(air.mode,"!FS!")!=0;
  }
  bool online()override{
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
    if(mockOnline())return air.linked(get_tmr10ms());
#endif
    return internalCrsf() && TELEMETRY_STREAMING() && air.linked(get_tmr10ms());
  }
  bool sendRequest(const uint8_t* payload,uint8_t n,bool write) override {
    if(!n || n>8 || !online() || !groundAllowed() || !outputTelemetryBuffer.isAvailable() || outputTelemetryBuffer.size)return false;
    if(write&&!canWrite())return false;
    uint8_t frame[14]={MODULE_ADDRESS,uint8_t(n+4),uint8_t(write?0x7c:0x7a),0xc8,0xea};
    memcpy(frame+5,payload,n);frame[5+n]=crc8(frame+2,n+3);
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
    if(mockOnline())return mockSend(frame,n+6);
#endif
    if(moduleState[INTERNAL_MODULE].mode!=MODULE_MODE_NORMAL)return false;
    auto id=stationTx.offer(frame,n+6,get_tmr10ms());
    if(!id)return false;
    ticket=id;return true;
  }
};

// Built once with ViewMain. Use the same font and palette as the touch UI.
void styleReturn(lv_obj_t* button){
  lv_obj_remove_style_all(button);
  lv_obj_set_size(button,208,50);
  lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE |
                            LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
  lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_FLOATING |
                          LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_radius(button,15,0);
  lv_obj_set_style_bg_color(button,lv_color_hex(ink),0);
  lv_obj_set_style_bg_opa(button,LV_OPA_COVER,0);
  lv_obj_set_style_border_width(button,2,0);
  lv_obj_set_style_border_opa(button,LV_OPA_COVER,0);
  auto caption=lv_label_create(button);
  if(!caption)return;
  lv_obj_remove_style_all(caption);
  lv_obj_clear_flag(caption,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_text_font(caption,face(19),0);
  lv_obj_set_style_text_color(caption,lv_color_hex(white),0);
  lv_label_set_text_static(caption,"←  返回 LOZ5I3I4");
  lv_obj_center(caption);
}

void backIcon(Window* parent){
  // Keep EdgeTX's own page hit target and cancellation handler above this mark.
  auto tile=lv_obj_create(parent->getLvObj());
  lv_obj_remove_style_all(tile);
  lv_obj_clear_flag(tile,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_pos(tile,7,7);lv_obj_set_size(tile,48,48);
  lv_obj_set_style_radius(tile,13,0);
  lv_obj_set_style_bg_opa(tile,LV_OPA_COVER,0);
  lv_obj_set_style_bg_color(tile,lv_color_hex(shade()),0);
  static const lv_point_t arrow[]={{27,14},{17,24},{27,34}};
  auto line=lv_line_create(tile);
  lv_obj_remove_style_all(line);
  lv_obj_clear_flag(line,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_line_color(line,lv_color_hex(accent()),0);
  lv_obj_set_style_line_width(line,3,0);lv_obj_set_style_line_rounded(line,true,0);
  lv_line_set_points(line,arrow,3);
}
// Splash and normal boot have the same lifetime and safety checks as EdgeTX.
static lv_obj_t* bootLayer=nullptr;
static uint8_t bootPhase=0;
void advanceSplash(unsigned ticks){
  if(!bootLayer)return;
  unsigned v=(ticks*3u)%288u;
  bootPhase=uint8_t(v>144?288-v:v);
  lv_area_t a{280,289,519,304};lv_obj_invalidate_area(bootLayer,&a);
}
bool splash(Window* parent){
  if(!parent)return false;
  user.load();palette(user.data.color,false);
  auto bg=lv_obj_create(parent->getLvObj());
  if(!bg)return false;
  lv_obj_remove_style_all(bg);lv_obj_set_size(bg,800,480);lv_obj_set_pos(bg,0,0);
  lv_obj_clear_flag(bg,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
  bootLayer=bg;
  lv_obj_add_event_cb(bg,[](lv_event_t* e){
    if(lv_event_get_target(e)==bootLayer)bootLayer=nullptr;
  },LV_EVENT_DELETE,nullptr);
  lv_obj_add_event_cb(bg,[](lv_event_t* e){
    // No per-frame allocation: only while the stock splash is on screen.
    static Scene scene;
    Painter p;p.sc=&scene;scene.reset();
    p.box(0,0,800,480,0x090a0e);
    p.img(0,0,&img_wake,p.primary==accents[0]?0xff4913:p.primary);
    p.img(157,175,&img_emblem,p.brand());
    p.img(269,179,&img_splash,white);
    p.text(0,256,800,"F  L  I  G  H  T      S  Y  S  T  E  M  S",13,muted,Center);
    p.box(293+bootPhase,295,70,3,p.brand(),2);
    p.text(32,436,325,"TX16S    /    MARK III",15,white);
    p.text(433,436,335,"EDGETX    2.12.6    /    LOZ5I3I4",13,muted,Right);
    scene.render(e);
  },LV_EVENT_DRAW_MAIN,nullptr);
  return true;
}

struct Fmt {
  char s[96]{};
  Fmt(const char* fmt,...){va_list a;va_start(a,fmt);vsnprintf(s,sizeof(s),fmt,a);va_end(a);}
  operator const char*()const{return s;}
};
static Fmt dec(int value,int precision=1,const char* unit=""){
  int d=precision==1?10:precision==2?100:1000;
  const uint32_t v=value<0?0u-uint32_t(value):uint32_t(value);
  return Fmt("%s%lu.%0*lu%s",value<0?"-":"",(unsigned long)(v/d),precision,(unsigned long)(v%d),unit);
}
static Fmt timeValue(int seconds){
  if(seconds>359999||seconds<-359999)return Fmt("--:--");
  int n=seconds<0?-seconds:seconds;
  if(n>=3600)return Fmt("%s%d:%02d:%02d",seconds<0?"-":"",n/3600,(n%3600)/60,n%60);
  return Fmt("%s%02d:%02d",seconds<0?"-":"",n/60,n%60);
}
static Fmt versionName(const Reader& bf){
  auto& a=bf.b[3];if(!a.has(0,3))return Fmt("--");
  int year=a.b(0);return Fmt("%d.%d.%d",year>=20?2000+year:year,a.b(1),a.b(2));
}
static Fmt keyText(const Block& v,int offset=0,int n=80){
  Fmt f("");v.str(f.s,sizeof(f.s),offset,n);return f;
}
static const char* const bodyName[]={"花式自由飞","竞速穿越","室内圈圈机","涵道航拍"};
static const char* const bodyLabel[]={"FREESTYLE","RACING","WHOOP","CINEWHOOP"};
static const char* const statNames[]={"卫星","地速","气压高度","信噪比","航向","爬升率"};
static const char* const colorName[]={"经典橙","薄荷","冰川","鸢尾","樱花","熔岩","琥珀","月白"};
static const char* const checks[]={"桨叶、电机与机架牢固","接收机和天线固定可靠","电池绑带、插头无松动","图传频道和功率已确认","开关位置与失控保护已检查","起飞区安全，人员已远离"};

enum PageId:uint8_t {Home,Models,Ground,Flight,ScriptHub,System,Telemetry,Appearance,Album,
  Preflight,Quick,Advanced,Instruments,Timers,About,Pack,Launcher,GroundIndex,StationEdit,StationConfirm,
  StationSaving,StationText,StationInfo,StationDiff,GroundLeave,StationRoute,StationSetting};
enum Act:uint8_t {Go,Native,Back,MenuAll,Classic,Control,Choose,Apply,Increment,Reset,Check,TimerAct,
  ScriptAction,BfPage,BfGroup,BfTurn,BfRefresh,BfLoad,BfLive,BfEntry,BfButton,BfEdit,BfDelta,
  BfConfirm,BfWrite,BfSave,BfText,BfKey,BfCancel,BfAcknowledge,BfInfo,BfChoice,BfRoute,BfNamed,BfAdjust,BfNumber,BfPair,BfSelect};
struct Hit{
  Area area;
  Act act;
  int a,b;
};
static constexpr int maxKeys=58;
struct MenuItem {
  Icon mark;
  const char* title;
  const char* descr;
  Act op;
  int id;
};
static constexpr PageId dock[]={Home,Models,Ground,Flight,ScriptHub,System};
static const char* const dockTitles[]={"飞行","模型","Betaflight","工具","脚本","系统"};
static constexpr Icon dockIcons[]={IC(home),IC(quad),IC(bf),IC(tune),IC(scripts),IC(gear)};

#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
static char uiReport[32768];
static uint8_t uiWorking=0;
bool isWorking(){return __atomic_load_n(&uiWorking,__ATOMIC_ACQUIRE)!=0;}
static uint8_t uiLock=0;
static void emitSimScene(int page,int count,int keys,const Hit* hits,const Scene& sc,const Reader& bf){
  __atomic_store_n(&uiWorking,bf.busy()?1:0,__ATOMIC_RELEASE);
  if(__atomic_test_and_set(&uiLock,__ATOMIC_ACQUIRE))return;
  int n=snprintf(uiReport,sizeof(uiReport),"page %d ops %d keys %d overflow %d msp %d dirty %d busy %d sent %lu got %lu err %lu\n",
    page,count,keys,int(sc.overflow),bf.api,bf.dirty,bf.busy(),(unsigned long)bf.io.sent,(unsigned long)bf.io.got,(unsigned long)bf.io.failures);
  for(int i=0;i<keys&&n<32000;i++){
    auto& h=hits[i];auto a=h.area;
    n+=snprintf(uiReport+n,sizeof(uiReport)-n,"B %d %d %d %d %d %d %d\n",a.x,a.y,a.w,a.h,int(h.act),h.a,h.b);
  }
  for(int i=0;i<count&&n<32000;i++){
    auto& o=sc.ops[i];if(o.kind!=Op::Label)continue;
    n+=snprintf(uiReport+n,sizeof(uiReport)-n,"T %d %d %d %d %s\n",o.r.x,o.r.y,o.r.w,o.r.h,o.value);
  }
  __atomic_clear(&uiLock,__ATOMIC_RELEASE);
}
void saveReport(const char* name){
  static char tmp[sizeof(uiReport)];
  if(__atomic_test_and_set(&uiLock,__ATOMIC_ACQUIRE))return;
  memcpy(tmp,uiReport,sizeof(tmp));__atomic_clear(&uiLock,__ATOMIC_RELEASE);
  auto fp=fopen(name,"wb");if(fp){fwrite(tmp,1,strlen(tmp),fp);fclose(fp);}
}
#endif

#include "station_data.inl"
class Deck:public Window,public Painter {
  ViewMain* host=nullptr;
  lv_timer_t* task=nullptr;
  RadioPort radio;
  Reader bf;
  Records<Sd> aircraft;
  PageId page=Home;
  PageId previous=Home;
  PageId trail[10]{};int depth=0;
  ButtonBase* buttons[maxKeys]{};
  Hit hits[maxKeys]{};
  // A button can move between a press and a release when an MSP reply
  // arrives. Resolve touches against the drawn scene, independently of
  // LVGL's deferred widget layout and of the reusable keyboard buttons.
  Hit held{};
  int heldIndex=-1,heldSection=-1,heldSub=-1,heldTurn=-1;
  PageId heldPage=Home;
  Area applied[maxKeys]{};
  static bool sameArea(const Area& a,const Area& b){
    return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;
  }
  int used=0,shown=0;
  bool hitOverflow=false,classic=false,visible=true;
  bool changed=true,first=true,themeChanged=false;
  uint32_t now=0,lastPaint=0,lastSession=0,lastBfRevision=0;
  Scene scene[2];
  Scene* front=nullptr;
  Choices prefs,plane;
  BitmapBuffer* photo=nullptr;
  lv_img_dsc_t photoDesc{};
  char photoId[LEN_BITMAP_NAME+1]{};
  char modelFile[LEN_MODEL_FILENAME+1]{};
  char toast[80]{};
  uint32_t noticeTime=0;
  int light=0,volume=0;
  int lastSim=0;
  int checklist=0;
  bool running=false;
  unsigned elapsed=0,began=0,lastLap=0,lap[4]{};
  int laps=0;
  void hit(int x,int y,int w,int h,Act op,int a=0,int b=0){
    if(used>=maxKeys){hitOverflow=true;return;}
    hits[used++]={{x,y,w,h},op,a,b};
  }
  void notify(const char* msg){
    snprintf(toast,sizeof(toast),"%s",msg);noticeTime=now;changed=true;
  }
  void btn(int x,int y,int w,int h,const char* title,Act op,int a=0,int b=0,bool major=false,bool enable=true){
    box(x,y,w,h,major&&enable?solid():enable?raised:panel,11);
    text(x+5,y+h/2,w-10,title,17,enable?(major?onSolid():white):dull,Center);
    if(enable)hit(x,y,w,h,op,a,b);
  }
  void ibtn(int x,int y,int w,int h,Icon ico,Act op,int a=0,int b=0,bool fill=true,bool enable=true){
    if(fill)box(x,y,w,h,raised,11);
    icon(ico,x+w/2,y+h/2,24,enable?white:edge);
    if(enable)hit(x,y,w,h,op,a,b);
  }
  void top(const char* title,const char* label="",bool back=true){
    if(back)ibtn(16,14,48,46,IC(prev),Back,0,0,true);
    else img(21,23,&img_crest,brand());
    text(82,36,267,title,26,white);
    if(*label)text(347,37,422,label,17,muted,Right);
  }
  void menuItem(int x,int y,int w,int h,const MenuItem& v){
    box(x,y,w,h,panel,15);
    box(x+14,y+(h-44)/2,44,44,shade(),13);
    icon(v.mark,x+36,y+h/2,24,primary);
    text(x+72,y+h/2-12,w-104,v.title,19);
    text(x+72,y+h/2+13,w-94,v.descr,15,muted);
    icon(IC(next),x+w-21,y+h/2,18,dull);
    hit(x,y,w,h,v.op,v.id);
  }
  void menuList(const MenuItem* a,int n,int y=78){
    int h=(401-y)/((n+1)/2);
    for(int i=0;i<n;i++)menuItem(20+(i%2)*386,y+(i/2)*h,374,h-9,a[i]);
  }
  int groupIndex()const{
    switch(page){
      case Home:case Instruments:case Telemetry:return 0;
      case Models:case Album:case Pack:return 1;
      case Ground:case GroundIndex:case StationEdit:case StationConfirm:case StationSaving:
      case StationText:case StationInfo:case StationDiff:case GroundLeave:case StationRoute:case StationSetting:return 2;
      case Flight:case Preflight:case Timers:return 3;
      case ScriptHub:case Launcher:return 4;
      default:return 5;
    }
  }
  void navigation(){
    const int x[]={13,135,251,426,551,673},w[]={120,114,173,123,120,114};
    int k=groupIndex();
    box(12,408,776,62,0x121820,16);rim(12,408,776,62,edge,16);
    for(int i=0;i<6;i++){
      int center=x[i]+w[i]/2;
      Color color=k==i?onSolid():muted;
      if(i==k){
        box(x[i]+5,414,w[i]-10,50,solid(),13);
      }
      icon(dockIcons[i],center-(i==2?47:24),439,24,color);
      text(center-(i==2?27:4),439,i==2?96:54,dockTitles[i],i==2?19:17,color);
      if(i==2&&(bf.uncertain||bf.dirty))box(x[i]+w[i]-14,421,9,9,bf.uncertain?red:amber,4);
      hit(x[i],408,w[i],62,Go,dock[i]);
    }
  }
  void loadPhoto(){
    if(photo){
      lv_img_cache_invalidate_src(&photoDesc);
      delete photo;photo=nullptr;
    }
    memcpy(photoId,g_model.header.bitmap,LEN_BITMAP_NAME);
    if(!plane.photo||!*photoId||!sdMounted())return;
    GET_FILENAME(filename,BITMAPS_PATH,g_model.header.bitmap,"");
    for(const char* p=photoId;*p;p++)if(*p=='/'||*p=='\\'||*p==':')return;
    auto& file=disk.file;
    if(f_open(&file,filename,FA_READ)!=FR_OK)return;
    uint8_t hdr[32]={};UINT n=0;
    bool ready=f_size(&file)<=768u*1024u&&f_read(&file,hdr,sizeof(hdr),&n)==FR_OK&&n==sizeof(hdr);
    if(f_close(&file)!=FR_OK||!ready)return;
    // Limit both compressed size and decoded dimensions. Decode only on change.
    uint32_t w=0,h=0;
    if(!memcmp(hdr,"\211PNG\r\n\032\n",8)){
      w=uint32_t(AirStats::be32(hdr+16));h=uint32_t(AirStats::be32(hdr+20));
    }else if(hdr[0]=='B'&&hdr[1]=='M'&&u32(hdr+14)>=40){
      w=u32(hdr+18);h=u32(hdr+22);
    }
    if(!w||!h||w>800||h>480)return;
    photo=BitmapBuffer::loadBitmap(filename,BMP_ARGB4444);
    if(!photo)return;
    photo->resizeToLVGL(422,240);
    if(!photo->getData()||photo->width()>422||photo->height()>240){delete photo;photo=nullptr;return;}
    photoDesc=artImage(reinterpret_cast<const char*>(photo->getData()),photo->width(),photo->height(),LV_IMG_CF_TRUE_COLOR_ALPHA);
  }
  void loadModel(){
    memcpy(modelFile,g_eeGeneral.currModelFilename,LEN_MODEL_FILENAME);
    aircraft.load(modelFile);plane=aircraft.data;loadPhoto();
    checklist=0;running=false;lastLap=elapsed=laps=0;
  }
  void saveStyle(){
    const bool ok=user.save(prefs);
    palette(prefs.color,true);themeChanged=true;
    notify(ok?"主题与布局已保存":"存储不可用，仅本次生效");
  }
  void savePlane(){
    bool ok=aircraft.save(plane);
    loadPhoto();
    notify(!ok?"存储不可用，仅本次生效":plane.photo&&!photo?"模型图片不可用，已使用内置机图":"已保存当前模型的偏好");
  }
  void dataCell(int x,int y,int width,const char* name,const char* value,const char* unit="",Color col=white,int size=26){
    text(x,y,width,name,15,muted);
    int n=tw(value,size);
    int extra=*unit?tw(unit,15)+6:0;
    text(x,y+29,width-extra,value,size,col);
    if(extra)text(x+bound(n+6,1,width-extra+6),y+33,extra-4,unit,15,dull);
  }
  int cells()const{
    auto& v=bf.b[130];
    if(plane.cells)return plane.cells;
    if(bf.usable&&v.b(0)>=1&&v.b(0)<=12&&now-v.stamp<18000)return v.b(0);
    return 0;
  }
  Fmt craft()const{
    if(bf.b[Craft].b(1))return keyText(bf.b[Craft],2);
    return keyText(bf.b[10]);
  }
  bool freshName()const{
    return bf.usable&&now-bf.b[150].stamp<18000&&
      now-(bf.b[Craft].b(1)?bf.b[Craft].stamp:bf.b[10].stamp)<18000&&
      (bf.b[Craft].b(1)||bf.b[10].n);
  }
  Fmt modelName()const{
    if(prefs.showNames&&freshName())return craft();
    Fmt s("%.*s",int(LEN_MODEL_NAME),g_model.header.name);
    if(!*s.s)return Fmt("%s",bodyName[plane.body]);
    return s;
  }
  Fmt statVal(int k)const{
    const auto& a=radio.air;
    switch(k){
      case 0:if(a.sats>=0)return Fmt("%d",a.sats);break;
      case 1:if(a.speed>=0)return dec(a.speed);break;
      case 2:if(a.baro!=AirStats::none)return dec(a.baro);break;
      case 3:if(a.snr!=AirStats::none)return Fmt("%d",a.snr);break;
      case 4:if(a.course>=0)return Fmt("%d",a.course/100);break;
      case 5:if(a.vario!=AirStats::none)return dec(a.vario,2);break;
    }
    return Fmt("--");
  }
  const char* statUnit(int k)const{
    static const char* u[]={"颗","km/h","m","dB","°","m/s"};return u[k];
  }
#include "dashboard.inl"
#include "scripts.inl"
#include "station.inl"

#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
  void recordScene(){
    if(sc->overflow||hitOverflow)printf("LOZ OVERFLOW %d %d\n",int(page),sc->count);
    emitSimScene(int(page),sc->count,used,hits,*sc,bf);
  }
#endif

  void enter(PageId id){
    numberVisible=false;
    bool wasStation=groupIndex()==2;
    clearTouch();previous=page;page=id;changed=true;first=true;toast[0]=0;
    if(id!=ScriptHub)closeDir();
    if(id==ScriptHub&&previous!=Launcher)startDir();
    if(id==Quick){
      light=BACKLIGHT_LEVEL_MAX-g_eeGeneral.backlightBright;
      volume=g_eeGeneral.speakerVolume+VOLUME_LEVEL_DEF;
    }
    if(id==Ground&&!wasStation)openStation();
  }
  void go(PageId id){
    if(bf.writing)return;
    if(groupIndex()==2&&(id==Home||id==Models||id==System||id==Flight||id==ScriptHub)){
      live=false;bf.stop();
    }
    if(id==page&&id!=Ground)return;
    if(id<=System)depth=0;
    else if(depth<10)trail[depth++]=page;
    enter(id);
  }
  void back(){
    if(groupIndex()==2){stationBack();return;}
    if(page==Home){host->openMenu();return;}
    PageId id=depth>0?trail[--depth]:Home;
    if(id==Appearance){prefs=user.data;palette(prefs.color,true);}
    enter(id);
  }
  void choose(int which,int v){
    switch(which){
      case 0:prefs.color=v;palette(v,true);themeChanged=true;break;
      case 1:prefs.layout=v;break;
      case 2:prefs.showNames=v;break;
      case 3:prefs.privacy=v;break;
      case 4:plane.body=v;plane.photo=0;break;
      case 5:plane.photo=1;break;
      case 6:plane.stat=v;break;
      case 7:plane.capacity=v;break;
      default:break;
    }
  }
  void increment(int k,int v){
    switch(k){
      case 0:plane.cells=bound(int(plane.cells)+v,0,12);break;
      case 1:plane.capacity=bound(int(plane.capacity)+v,0,30000);break;
      case 2:plane.warning=bound(int(plane.warning)+v,270,400);break;
      case 3:{
        int m=5;
        if(g_eeGeneral.backlightMode!=e_backlight_mode_on&&g_eeGeneral.blOffBright>m)m=g_eeGeneral.blOffBright;
        light=bound(light+v,m,BACKLIGHT_LEVEL_MAX);break;
      }
      case 4:volume=bound(volume+v,0,VOLUME_LEVEL_MAX);break;
    }
  }
  void watchAction(int a){
    if(a==0){
      if(running)elapsed+=now-began;else began=now;
      running=!running;
    }else if(a==1&&running){
      unsigned t=elapsed+now-began;
      if(t==lastLap)return;
      if(laps>=4){memmove(lap,lap+1,3*sizeof(lap[0]));laps=3;}
      lap[laps++]=t-lastLap;lastLap=t;
    }else if(a==2&&!running){elapsed=lastLap=0;laps=0;}
  }
  void clearTouch(){
    if(heldIndex>=0&&heldIndex<maxKeys&&buttons[heldIndex])
      lv_obj_clear_state(buttons[heldIndex]->getLvObj(),LV_STATE_PRESSED);
    heldIndex=-1;
  }
  int atPoint(int x,int y)const{
    for(int i=used-1;i>=0;i--){
      const auto& a=hits[i].area;
      if(x>=a.x&&x<a.x+a.w&&y>=a.y&&y<a.y+a.h)return i;
    }
    return -1;
  }
  void onFinger(lv_event_t* e){
    auto event=lv_event_get_code(e);
    if(event==LV_EVENT_PRESS_LOST){clearTouch();return;}
    if(event!=LV_EVENT_PRESSED&&event!=LV_EVENT_PRESSING&&event!=LV_EVENT_CLICKED)return;
    if(deleted()||!visible||classic||Layer::back()!=host)return;
    auto dev=lv_indev_get_act();
    if(!dev||lv_indev_get_type(dev)!=LV_INDEV_TYPE_POINTER)return;
    lv_point_t p;lv_indev_get_point(dev,&p);
    lv_area_t base;lv_obj_get_coords(lvobj,&base);
    int idx=atPoint(p.x-base.x1,p.y-base.y1);
    if(event==LV_EVENT_PRESSED){
      clearTouch();
      if(idx<0)return;
      held=hits[idx];heldPage=page;heldIndex=idx;
      heldSection=st.index;heldSub=st.sub;heldTurn=st.turn;
      auto group=static_cast<lv_group_t*>(lv_obj_get_group(buttons[idx]->getLvObj()));
      auto current=group?lv_group_get_focused(group):nullptr;
      if(current)lv_obj_clear_state(current,LV_STATE_FOCUS_KEY);
      lv_obj_add_state(buttons[idx]->getLvObj(),LV_STATE_PRESSED);
      return;
    }
    if(heldIndex<0)return;
    if(idx<0||page!=heldPage||st.index!=heldSection||st.sub!=heldSub||st.turn!=heldTurn||
       !sameArea(held.area,hits[idx].area)||held.act!=hits[idx].act||
       held.a!=hits[idx].a||held.b!=hits[idx].b){
      clearTouch();return;
    }
    if(event==LV_EVENT_CLICKED){
      clearTouch();
      action(idx);
    }
  }
  // Blank areas of the overlay must never open ViewMain's quick menu.
  void onClicked()override{}
  void action(int idx){
    if(deleted()||classic||!visible||Layer::back()!=host||idx<0||idx>=used)return;
    auto h=hits[idx];
    if(bf.writing&&h.act!=BfCancel)return;
    now=get_tmr10ms();changed=true;toast[0]=0;
    switch(h.act){
      case Native:
        closeDir();bf.stop();live=false;
        QuickMenu::openPage(QMPage(h.a));return;
      case Classic:classicMode(true);return;
      case MenuAll:host->openMenu();return;
      case Back:back();break;
      case Go:go(PageId(h.a));break;
      case Choose:choose(h.a,h.b);break;
      case Increment:increment(h.a,h.b);break;
      case Reset:
        if(h.a==0){plane.cells=0;plane.capacity=0;plane.warning=350;}
        if(h.a==1)checklist=0;
        if(h.a==2)radio.air.resetStats();
        break;
      case Apply:
        if(h.a==0)saveStyle();
        if(h.a==1)savePlane();
        if(h.a==2){
          if(g_eeGeneral.speakerVolume!=volume-VOLUME_LEVEL_DEF||
             g_eeGeneral.backlightBright!=BACKLIGHT_LEVEL_MAX-light){
            g_eeGeneral.speakerVolume=volume-VOLUME_LEVEL_DEF;
            g_eeGeneral.backlightBright=BACKLIGHT_LEVEL_MAX-light;
            storageDirty(EE_GENERAL);resetBacklightTimeout();
          }
          notify("亮度和音量已保存");
        }
        break;
      case Check:if(h.a>=0&&h.a<6)checklist^=1<<h.a;break;
      case TimerAct:watchAction(h.a);break;
      case ScriptAction:scriptAction(h.a,h.b);break;
      default:stationAction(h);break;
    }
    if(!deleted()&&!classic&&visible&&Layer::back()==host)paintPage();
  }
  void paintPage(){
    if(classic||!visible||deleted())return;
    now=get_tmr10ms();lastPaint=now;changed=false;
    sc=front==&scene[0]?&scene[1]:&scene[0];sc->reset();
    classicBf=groupIndex()==2&&accent()==accents[0];
    Color drawColor=classicBf?0xffbb00:accent();
    if(primary!=drawColor)themeChanged=true;
    primary=drawColor;
    used=0;hitOverflow=false;
    box(0,0,800,480,ink);
    switch(page){
      case Home:if(prefs.layout)instruments();else home();navigation();break;
      case Models:modelList();navigation();break;
      case Flight:flightList();navigation();break;
      case ScriptHub:scripts();navigation();break;
      case Launcher:scriptLaunch();break;
      case System:systemList();navigation();break;
      case Telemetry:telemetryPage();break;
      case Instruments:instruments();navigation();break;
      case Appearance:appearance();break;
      case Album:album();break;
      case Pack:powerProfile();break;
      case Quick:controlCenter();navigation();break;
      case Advanced:advancedList();navigation();break;
      case Preflight:flightCheck();navigation();break;
      case Timers:watch();navigation();break;
      case About:about();navigation();break;
      default:station();break;
    }
    if(*toast){
      if(now-noticeTime>205)toast[0]=0;
      else{
        int w=bound(tw(toast,17)+58,150,730);
        box((800-w)/2,350,w,47,0x33383f,15,252);
        text((800-w)/2+10,373,w-20,toast,17,white,Center);
      }
    }
    const auto* old=front;front=sc;
    sc->refresh(lvobj,first?nullptr:old);
    for(int i=0;i<used;i++){
      auto b=buttons[i];auto o=b->getLvObj();auto r=hits[i].area;
      if(themeChanged)lv_obj_set_style_outline_color(o,lv_color_hex(primary),LV_STATE_FOCUS_KEY);
      if(i>=shown||!sameArea(applied[i],r)){
        b->setRect({r.x,r.y,r.w,r.h});applied[i]=r;
      }
      if(i>=shown)b->show();
    }
    for(int i=used;i<shown;i++)buttons[i]->hide();
    shown=used;
    if(first&&used){
      auto target=buttons[0]->getLvObj();lv_group_focus_obj(target);
      if(page==Home)lv_obj_clear_state(target,LV_STATE_FOCUS_KEY);
    }
    first=false;themeChanged=false;
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
    recordScene();
#endif
  }
  void tick(){
    if(deleted()||classic||!visible)return;
#if defined(SIMU) && defined(LOZ_SIMULATOR_TEST)
    int power=mockPowerStep();
    if(power>=0&&power<=100)drawShutdownAnimation(power,100,nullptr);
    else if(power==-1)cancelShutdownAnimation();
    if(lastSim!=mockSession()){
      lastSim=mockSession();bf.clear(true);radio.air.reset();airInbox.drain();changed=true;
    }
#endif
    now=get_tmr10ms();
    if(Layer::back()!=host){
      if(bf.busy())bf.stop();
      radio.updateAir(now);
      if(lastSession!=radio.air.session||!radio.online()){
        if(bf.identified||bf.api||bf.dirty)bf.clear(true);
      }
      live=false;return;
    }
    if(strncmp(modelFile,g_eeGeneral.currModelFilename,LEN_MODEL_FILENAME)){
      airInbox.drain();radio.air.reset();bf.clear(true);loadModel();depth=0;live=false;enter(Home);
    }else if(memcmp(photoId,g_model.header.bitmap,LEN_BITMAP_NAME)){
      loadPhoto();changed=true;
    }
    radio.updateAir(now);
    if(lastSession!=radio.air.session){
      if(bf.usable||bf.busy())bf.clear(true);
      lastSession=radio.air.session;
      live=false;changed=true;
    }
    bf.tick(now);
    if(page==ScriptHub)scanStep();
    if(groupIndex()==2)stationTick();
    if(lastBfRevision!=bf.revision){
      if(!bf.busy()||now-lastPaint>=10){changed=true;lastBfRevision=bf.revision;}
    }
    unsigned pace=(page==Timers&&running)?10:page==Home||page==Telemetry||page==Instruments?20:groupIndex()==2?35:100;
    if(changed||now-lastPaint>=pace)paintPage();
  }
public:
  explicit Deck(ViewMain* owner):Window(owner,{0,0,800,480}),host(owner),bf(radio,replies),aircraft(disk){
    lv_obj_remove_style_all(lvobj);lv_obj_set_size(lvobj,800,480);lv_obj_set_pos(lvobj,0,0);
    lv_obj_clear_flag(lvobj,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(lvobj,255,0);lv_obj_set_style_bg_color(lvobj,lv_color_hex(ink),0);
    lv_obj_add_event_cb(lvobj,[](lv_event_t* e){
      auto self=static_cast<Deck*>(lv_event_get_user_data(e));
      if(self->front&&!self->deleted())self->front->render(e);
    },LV_EVENT_DRAW_MAIN,this);
    airInbox.drain();replies.drain();
    user.load();prefs=user.data;palette(prefs.color,true);loadModel();
    for(int i=0;i<maxKeys;i++){
      auto b=buttons[i]=new ButtonBase(this,{0,0,1,1},[this,i]()->uint8_t{action(i);return 0;});
      auto o=b->getLvObj();
      lv_obj_remove_style_all(o);
      lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLL_ON_FOCUS|LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_EVENT_BUBBLE);
      lv_obj_set_style_radius(o,11,0);
      lv_obj_set_style_bg_color(o,lv_color_hex(white),LV_STATE_PRESSED);
      lv_obj_set_style_bg_opa(o,42,LV_STATE_PRESSED);
      lv_obj_set_style_outline_color(o,lv_color_hex(primary),LV_STATE_FOCUS_KEY);
      lv_obj_set_style_outline_width(o,2,LV_STATE_FOCUS_KEY);
      lv_obj_set_style_outline_pad(o,-2,LV_STATE_FOCUS_KEY);
      b->hide();
    }
    // The single transparent surface stays in front of all reusable LVGL
    // buttons. Encoder and key events still go to their original controls.
    auto glass=lv_obj_create(lvobj);
    if(!glass){hide();classic=true;return;}
    lv_obj_remove_style_all(glass);
    lv_obj_set_pos(glass,0,0);lv_obj_set_size(glass,800,480);
    lv_obj_clear_flag(glass,LV_OBJ_FLAG_CLICK_FOCUSABLE|LV_OBJ_FLAG_EVENT_BUBBLE|
       LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(glass,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(glass,[](lv_event_t* e){
      static_cast<Deck*>(lv_event_get_user_data(e))->onFinger(e);
    },LV_EVENT_ALL,this);
    paintPage();
    task=lv_timer_create([](lv_timer_t* t){static_cast<Deck*>(t->user_data)->tick();},30,this);
    if(!task){hide();classic=true;}
  }
  bool active()const{return task&&!classic;}
  void classicMode(bool on){
    if(!task||bf.writing)return;
    clearTouch();closeDir();airInbox.drain();radio.air.reset();lastSession=0;bf.clear(true);live=false;classic=on;
    Window::show(!on&&visible);
    if(!on){depth=0;enter(Home);paintPage();}
    host->lozVisibility(!on);
  }
  void setVisible(bool v){
    visible=v;
    if(!v){clearTouch();live=false;if(bf.busy())bf.stop();closeDir();}
    else {if(page==ScriptHub)startDir();changed=true;}
    Window::show(v&&!classic);
  }
  void shortcut(int k){
    if(!active()||bf.writing)return;
    now=get_tmr10ms();
    if(k==0)go(System);
    if(k==1)go(Models);
    if(k==2)go(Ground);
    if(k==3||k==4){
      if(page==Ground)stationTurn(k==3?-1:1);
      else go(dock[(groupIndex()+(k==3?5:1))%6]);
    }
    if(k==5)back();
    if(!deleted()&&visible)paintPage();
  }
  void deleteLater(bool detach=true,bool trash=true)override{
    if(task){lv_timer_del(task);task=nullptr;}
    closeDir();bf.stop();front=nullptr;
    if(photo){lv_img_cache_invalidate_src(&photoDesc);delete photo;photo=nullptr;}
    Window::deleteLater(detach,trash);
  }
};
Deck* attach(ViewMain* host){return new Deck(host);}
bool active(Deck* d){return d&&d->active();}
void shortcut(Deck* d,int k){if(d)d->shortcut(k);}
void visible(Deck* d,bool v){if(d)d->setVisible(v);}
void restore(Deck* d){if(d)d->classicMode(false);}
} // namespace loz
