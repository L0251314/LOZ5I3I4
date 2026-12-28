// GPL-2.0-or-later. Runs EdgeTX's native drivers against a private test directory.
// No serial device, USB access, RF or hardware. The input script is read on stdin.
#include "edgetx.h"
#include "simulcd.h"
#include "simpgmspace.h"
#include <thread>
#include <mutex>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace loz { void mockSelect(int api); void mockAux(int ch,int us); bool mockPause(bool value); void saveReport(const char* name); bool isWorking(); void mockPower(int value); }

// Bench diagnostics only. The hardware build never includes this translation unit.
static std::array<pixel_t, 800*480> latestFrame{};
static std::mutex frameLock;
static bool frameReady = false;
static_assert(sizeof(pixel_t)==2 && LCD_W==800 && LCD_H==480);
static void receiveFrame(const pixel_t* data) {
  std::lock_guard<std::mutex> guard(frameLock);
  memcpy(latestFrame.data(), data, sizeof latestFrame);
  frameReady = true;
}
static void initBench() {
  simuSetFrameConsumer(receiveFrame);
  simuInit();
}
static int16_t testAxes[4]{};
uint16_t simu_get_analog(uint8_t idx){
  return idx<4?2048+__atomic_load_n(testAxes+idx,__ATOMIC_ACQUIRE):2048;
}
static void printChannels(){
  printf("BENCH %d %d %d %d",int(g_model.moduleData[INTERNAL_MODULE].type==MODULE_TYPE_CROSSFIRE),
     int(g_model.moduleData[INTERNAL_MODULE].channelsStart),
     int(g_model.moduleData[INTERNAL_MODULE].crsf.crsfArmingMode),
     int(g_model.disableThrottleWarning));
  for(int i=0;i<16;i++)printf(" %d",int(channelOutputs[i]));
  putchar(10);
}

static void pauseFor(int ms){
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
static void touchAt(int x,int y) {
  simTouchState.tapCount=0;
  simTouchState.startX=simTouchState.x=x;
  simTouchState.startY=simTouchState.y=y;
  simTouchState.event=TE_DOWN;simTouchOccured=true;
  pauseFor(145);
  simTouchState.event=TE_UP;simTouchState.tapCount=1;simTouchOccured=true;
  pauseFor(340);
}
static int keyIndex(const char* name){
  if(!strcmp(name,"SYS"))return KEY_SYS;
  if(!strcmp(name,"MODEL"))return KEY_MODEL;
  if(!strcmp(name,"TELE"))return KEY_TELE;
  if(!strcmp(name,"UP"))return KEY_PAGEUP;
  if(!strcmp(name,"DOWN"))return KEY_PAGEDN;
  if(!strcmp(name,"EXIT"))return KEY_EXIT;
  if(!strcmp(name,"ENTER"))return KEY_ENTER;
  return -1;
}
#if defined(LOZ_WIN32_PREVIEW)
#include "preview.h"
#include "os/time.h"
#include "hal/rotary_encoder.h"
extern volatile rotenc_t rotencValue;
extern volatile uint32_t rotencDt;
namespace localPreview {
void start(){
  initBench();
  loz::mockSelect(49);
  simuStart(true,"LOZ5I3I4-VirtualSD","LOZ5I3I4-VirtualSD");
}
void stop(){simuStop();}
void setFlight(int api){loz::mockSelect(api);}
void press(const char* name,bool down){
  auto key=keyIndex(name);
  if(key>=0)simuSetKey(key,down);
}
void turn(int steps){
  static uint32_t last=0;
  const auto now=time_get_ms();
  if(g_eeGeneral.rotEncMode==ROTARY_ENCODER_MODE_INVERT_BOTH)steps=-steps;
  rotencValue+=steps*ROTARY_ENCODER_GRANULARITY;
  rotencDt+=now-last;last=now;
}
void touch(int mode,int x,int y){
  auto& t=simTouchState;
  if(mode==0){
    t.startX=t.x=x;t.startY=t.y=y;t.event=TE_DOWN;t.tapCount=0;t.deltaX=t.deltaY=0;
  }else if(mode==1){
    if(t.event!=TE_SLIDE && abs(x-t.startX)<6&&abs(y-t.startY)<6)return;
    t.deltaX+=x-t.x;t.deltaY+=y-t.y;t.x=x;t.y=y;t.event=TE_SLIDE;
  }else{
    bool slide=t.event==TE_SLIDE;
    t.event=slide?TE_SLIDE_END:TE_UP;t.tapCount=slide?0:1;
  }
  simTouchOccured=true;
}
void snapshot(void* rgb565){
  std::lock_guard<std::mutex> guard(frameLock);
  memcpy(rgb565,latestFrame.data(),sizeof latestFrame);
}
}
#endif
int main(int argc,char** argv){
#if defined(LOZ_WIN32_PREVIEW)
  if(argc==1)return localPreview::display(false);
  if(argc==2&&!strcmp(argv[1],"--self-check"))return localPreview::display(true);
#endif
  if(argc!=2||strcmp(argv[1],"card"))return 2;
  setbuf(stdout,nullptr);
  initBench();
  simuStart(std::getenv("LOZ_TEST_SPLASH")!=nullptr,argv[1],argv[1]);
  char line[120],name[60];
  while(fgets(line,sizeof(line),stdin)){
    int a=0,b=0;
    if(sscanf(line,"wait %d",&a)==1)pauseFor(a);
    else if(!strncmp(line,"settle",6)){
      pauseFor(120);
      for(int i=0;i<450&&loz::isWorking();i++)pauseFor(50);
      if(loz::isWorking()){printf("SIM SETTLE TIMEOUT\n");simuStop();return 9;}
      pauseFor(180);
    }
    else if(!strncmp(line,"report",6))printChannels();
    else if(sscanf(line,"axis %d %d",&a,&b)==2){
      if(a<0||a>=4||b<0||b>4095)return 8;
      __atomic_store_n(testAxes+a,int16_t(b-2048),__ATOMIC_RELEASE);
    }
    else if(sscanf(line,"sw %d %d",&a,&b)==2){
      if(a<0||a>=8||b<-1||b>1)return 8;
      simuSetSwitch(a,b);
    }
    else if(sscanf(line,"fixture %d",&a)==1)loz::mockSelect(a);
    else if(sscanf(line,"aux %d %d",&a,&b)==2)loz::mockAux(a,b);
    else if(sscanf(line,"outage %d",&a)==1)loz::mockPause(a!=0);
    else if(sscanf(line,"power %d",&a)==1)loz::mockPower(a);
    else if(sscanf(line,"tap %d %d",&a,&b)==2)touchAt(a,b);
#if defined(LOZ_WIN32_PREVIEW)
    else if(!strncmp(line,"drag ",5)) {
      int x,y;
      if(sscanf(line,"drag %d %d %d %d",&a,&b,&x,&y)!=4)return 8;
      if(a<0||a>=800||b<0||b>=480||x<0||x>=800||y<0||y>=480)return 8;
      localPreview::touch(0,a,b);
      pauseFor(90);
      for(int i=1;i<=12;++i){
        localPreview::touch(1,a+(x-a)*i/12,b+(y-b)*i/12);
        pauseFor(35);
      }
      localPreview::touch(2,x,y);
      pauseFor(350);
    }
#endif
    else if(sscanf(line,"key %40s %d",name,&a)==2){
      const int key=keyIndex(name);if(key<0)return 3;
      simuSetKey(key,true);pauseFor(a);simuSetKey(key,false);pauseFor(300);
    }else if(sscanf(line,"save %40[a-zA-Z0-9_-]",name)==1){
      char file[80];snprintf(file,sizeof(file),"%s.rgb565",name);
      {
      std::lock_guard<std::mutex> guard(frameLock);
      if(!frameReady)return 4;
      FILE* f=fopen(file,"wb");
      if(!f)return 5;
      auto count=fwrite(latestFrame.data(),2,800*480,f);
      fclose(f);
      if(count!=800*480)return 6;
      }
      snprintf(file,sizeof(file),"%s.ui",name);loz::saveReport(file);
      printf("Saved %s\n",file);
    }
  }
  simuStop();
  return 0;
}
