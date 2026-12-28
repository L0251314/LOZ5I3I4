// SPDX-License-Identifier: GPL-2.0-or-later
// Portable Win32 host for the *actual* EdgeTX simulator. Does not talk to USB,
// a serial port, an RF module or a real radio. Never used by the ARM firmware.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <algorithm>
#include "preview.h"
#include "seed.h"

namespace loz { void mockAux(int ch,int us); bool mockPause(bool value); bool mockPaused(); }
namespace localPreview {
namespace {
constexpr int W=1112,H=650,X=28,Y=93;
constexpr COLORREF bg=RGB(13,15,19),panel=RGB(26,30,37),fg=RGB(241,244,248),
 dim=RGB(158,169,186),accent=RGB(255,118,61),green=RGB(100,217,176);
struct Btn{
  int x,y,w,h;
  const wchar_t* text;
  const char* key;
  int vk;
  int link;
};
constexpr int side=865;
constexpr Btn controls[]={
 {side,146,101,45,L"TELE    F1","TELE",VK_F1,-1},
 {side+110,146,101,45,L"MDL    F2","MODEL",VK_F2,-1},
 {side,199,101,45,L"SYS     F3","SYS",VK_F3,-1},
 {side+110,199,101,45,L"EXIT   Esc","EXIT",VK_ESCAPE,-1},
 {side,252,101,45,L"PG UP","UP",VK_PRIOR,-1},
 {side+110,252,101,45,L"PG DN","DOWN",VK_NEXT,-1},
 {side,305,211,45,L"确认       Enter","ENTER",VK_RETURN,-1},
 {side,410,101,37,L"4.4","",0,45},
 {side+110,410,101,37,L"4.5","",0,46},
 {side,452,101,37,L"2025.12","",0,47},
 {side+110,452,101,37,L"2026.6","",0,48},
 {side,494,101,37,L"2026.12","",0,49},
 {side+110,494,101,37,L"无响应","",0,98},
 {side,536,101,37,L"解锁拦截","",0,99},
 {side+110,536,101,37,L"断开链路","",0,0}
};
constexpr int N=sizeof(controls)/sizeof(Btn);
uint16_t pixels[800*480];
HWND win;
HDC dc;
HBITMAP image;
void* bits;
HFONT heading,label,small,button,logo;
int mode=49,held=-1,hover=-1;
bool touching=false,testing=false;
bool keyDown[N]={};
uint64_t releaseAt=0,pressTime=0;
int lastX=0,lastY=0;
uint64_t startTime=0;
int result=0;
RECT target{};
void box(int x,int y,int w,int h,COLORREF color,int radius=0){
  auto oldPen=SelectObject(dc,GetStockObject(NULL_PEN));
  auto brush=CreateSolidBrush(color);
  auto old=SelectObject(dc,brush);
  if(radius)RoundRect(dc,x,y,x+w+1,y+h+1,radius*2,radius*2);
  else Rectangle(dc,x,y,x+w+1,y+h+1);
  SelectObject(dc,oldPen);SelectObject(dc,old);DeleteObject(brush);
}
HFONT font(const wchar_t* family,int size,int weight,bool italic=false){
  return CreateFontW(-size,0,0,0,weight,italic,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
   CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,family);
}
void text(int x,int y,int width,int h,const wchar_t* s,COLORREF color,HFONT f,UINT align=DT_LEFT){
  RECT r={x,y,x+width,y+h};
  SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
  auto old=SelectObject(dc,f);
  DrawTextW(dc,s,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
  SelectObject(dc,old);
}
void render(){
  box(0,0,W,H,bg);
  box(27,32,6,22,accent,2);
  text(42,14,198,55,L"LOZ5I3I4",fg,logo);
  text(229,20,480,46,L"TX16S MK3    /    原生固件模拟器",dim,heading);
  box(879,22,204,41,RGB(24,32,35),19);
  auto status=mode==0?dim:mode==99||mode==98?RGB(255,158,103):green;
  box(895,38,9,9,status,5);
  text(917,21,160,42,mode==0?L"离线    /    无遥测":mode==98?L"测试    /    无响应":mode==99?L"测试    /    已解锁":L"本地模拟    /    无射频",status,label);
  box(X-7,Y-7,814,494,RGB(43,48,57),13);
  box(X-5,Y-5,810,490,RGB(6,8,10),11);
  struct Format{BITMAPINFOHEADER hdr;DWORD masks[3];} in{};
  in.hdr.biSize=sizeof(BITMAPINFOHEADER);in.hdr.biWidth=800;in.hdr.biHeight=-480;
  in.hdr.biPlanes=1;in.hdr.biBitCount=16;in.hdr.biCompression=BI_BITFIELDS;
  in.masks[0]=0xf800;in.masks[1]=0x07e0;in.masks[2]=0x001f;
  snapshot(pixels);
  SetDIBitsToDevice(dc,X,Y,800,480,0,0,0,480,pixels,reinterpret_cast<BITMAPINFO*>(&in),DIB_RGB_COLORS);
  box(side-14,Y-7,240,494,panel,13);
  text(side,98,218,41,L"按键  /  CONTROLS",dim,small);
  box(side,369,211,1,RGB(54,59,69));
  text(side,371,220,38,L"模拟飞控  /  BETAFLIGHT",dim,small);
  for(int i=0;i<N;i++){
    auto& b=controls[i];
    bool active=held==i||keyDown[i]||b.link==mode;
    COLORREF base=active?(mode==99&&b.link==99?RGB(174,49,32):RGB(194,68,20)):
                  hover==i?RGB(63,70,82):RGB(41,47,58);
    box(b.x,b.y,b.w,b.h,base,9);
    text(b.x,b.y,b.w,b.h,b.text,fg,button,DT_CENTER);
  }
  text(28,590,820,25,L"按 TELE 进入 Betaflight。数字 2 到 9 切换对应的 AUX 三段位置，F8 暂停或恢复模拟回传。",fg,label);
  text(28,616,900,22,L"仅供本地体验，模拟设置存放在 LOZ5I3I4-VirtualSD 中。按 EXIT 返回。标准桌面点底部按钮或长按 TELE 切回。",dim,small);
  bool offline=loz::mockPaused();
  text(894,590,188,29,offline?L"回传暂停    F8 恢复":L"LOZ5I3I4     0.5.0 RC3",offline?accent:dim,small,DT_RIGHT);
}
void layout(HWND h){
  RECT r{};GetClientRect(h,&r);
  if(!r.right||!r.bottom)return;
  double f=std::min(r.right/double(W),r.bottom/double(H));
  int w=int(W*f+.5),d=int(H*f+.5);
  target.left=(r.right-w)/2;target.top=(r.bottom-d)/2;
  target.right=target.left+w;target.bottom=target.top+d;
}
int hit(int x,int y){
  for(int i=0;i<N;i++){
    auto& b=controls[i];
    if(x>=b.x&&y>=b.y&&x<b.x+b.w&&y<b.y+b.h)return i;
  }
  return -1;
}
void release(){
  if(touching)touch(2,lastX,lastY);
  if(held>=0&&controls[held].link<0)press(controls[held].key,false);
  touching=false;held=-1;releaseAt=0;
}
void allUp(){
  release();
  for(int i=0;i<N;i++)if(keyDown[i]){press(controls[i].key,false);keyDown[i]=false;}
}
void pointer(UINT action,int x,int y){
  hover=hit(x,y);
  if(action==WM_LBUTTONDOWN){
    release();
    pressTime=GetTickCount64();
    if(hover>=0){
      auto& b=controls[hover];held=hover;
      if(b.link>=0){mode=b.link;setFlight(mode);}
      else press(b.key,true);
    }else if(x>=X&&x<X+800&&y>=Y&&y<Y+480){
      touching=true;lastX=x-X;lastY=y-Y;touch(0,lastX,lastY);
    }
  }else if(action==WM_MOUSEMOVE&&touching&&!releaseAt){
    lastX=std::clamp(x-X,0,799);lastY=std::clamp(y-Y,0,479);
    touch(1,lastX,lastY);
  }else if(action==WM_LBUTTONUP){
    // Give the simulated MCU at least two display ticks for a short click.
    if(GetTickCount64()<pressTime+110)releaseAt=pressTime+110;
    else release();
  }
}
// Hidden self check uses the same Win32 handlers and a real memory DC. No
// input is synthesized outside this process and no visible window is opened.
void desktopTest(HWND hwnd){
  struct Step {int ms;int which;int x,y;};
  static const Step plan[]={
    {1000,0,0,0},{1750,1,0,0},{1980,2,0,0},
    {3450,1,0,0},{3660,2,0,0},
    // The preceding simulated EXIT only closes the throttle warning.
    {6480,3,0,0},{6920,4,0,0},{7140,5,0,0},
    {7880,6,X+757,Y+30},{8090,7,X+757,Y+30},
    {8870,6,X+310,Y+102},{9030,7,X+310,Y+102},
    {13400,8,0,0},{13700,9,0,0}};
  static size_t step=0;
  if(step>=sizeof(plan)/sizeof(Step)||GetTickCount64()-startTime<uint64_t(plan[step].ms))return;
  auto s=plan[step++];
  switch(s.which){
    case 1: SendMessageW(hwnd,WM_KEYDOWN,VK_ESCAPE,0);break;
    case 2: SendMessageW(hwnd,WM_KEYUP,VK_ESCAPE,0);break;
    case 4: SendMessageW(hwnd,WM_KEYDOWN,VK_F1,0);break;
    case 5: SendMessageW(hwnd,WM_KEYUP,VK_F1,0);break;
    case 6: pointer(WM_LBUTTONDOWN,s.x,s.y);break;
    case 7: pointer(WM_LBUTTONUP,s.x,s.y);break;
    case 9: SendMessageW(hwnd,WM_CLOSE,0,0);break;
    default:{
      render();GdiFlush();
      FILE* f=fopen(s.which==0?"shell-boot.bgra":s.which==3?"shell-home.bgra":"shell-bf.bgra","wb");
      if(!f){result=8;break;}
      if(fwrite(bits,4,W*H,f)!=W*H)result=9;
      fclose(f);break;
    }
  }
}
LRESULT CALLBACK handler(HWND h,UINT msg,WPARAM k,LPARAM l){
  switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_SIZE:layout(h);return 0;
    case WM_GETMINMAXINFO:{
      auto limit=reinterpret_cast<MINMAXINFO*>(l);
      limit->ptMinTrackSize.x=740;limit->ptMinTrackSize.y=470;return 0;
    }
    case WM_TIMER:
      if(releaseAt&&GetTickCount64()>=releaseAt)release();
      if(testing){desktopTest(h);return 0;}
      InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_PAINT:{
      PAINTSTRUCT ps;
      auto out=BeginPaint(h,&ps);
      RECT r{};GetClientRect(h,&r);
      if(dc&&target.right>target.left){
        render();
        int w=target.right-target.left,d=target.bottom-target.top;
        if(target.left>0||target.top>0){
          ExcludeClipRect(out,target.left,target.top,target.right,target.bottom);
          FillRect(out,&r,reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
          SelectClipRgn(out,nullptr);
        }
        if(w==W&&d==H)BitBlt(out,target.left,target.top,w,d,dc,0,0,SRCCOPY);
        else{
          SetStretchBltMode(out,HALFTONE);SetBrushOrgEx(out,0,0,nullptr);
          StretchBlt(out,target.left,target.top,w,d,dc,0,0,W,H,SRCCOPY);
        }
      }
      EndPaint(h,&ps);return 0;
    }
    case WM_LBUTTONDOWN:case WM_MOUSEMOVE:case WM_LBUTTONUP:{
      if(target.right==target.left||target.bottom==target.top)return 0;
      int x=MulDiv(GET_X_LPARAM(l)-target.left,W,target.right-target.left);
      int y=MulDiv(GET_Y_LPARAM(l)-target.top,H,target.bottom-target.top);
      if(msg==WM_LBUTTONDOWN){SetCapture(h);SetFocus(h);}
      pointer(msg,x,y);
      if(msg==WM_LBUTTONUP)ReleaseCapture();
      bool clickable=hover>=0||(x>=X&&x<X+800&&y>=Y&&y<Y+480);
      SetCursor(LoadCursorW(nullptr,clickable?IDC_HAND:IDC_ARROW));
      return 0;
    }
    case WM_KEYDOWN:case WM_KEYUP:{
      bool down=msg==WM_KEYDOWN;
      if(k==VK_F8||(k>='2'&&k<='9')){
        if(down&&!(l&(1UL<<30))){
          if(k==VK_F8)loz::mockPause(!loz::mockPaused());
          else loz::mockAux(int(k-'0'),-1);
        }
        return 0;
      }
      if(down&&(k==VK_LEFT||k==VK_RIGHT||k==VK_UP||k==VK_DOWN)){
        turn(k==VK_LEFT||k==VK_UP?-1:1);return 0;
      }
      for(int i=0;i<N;i++)if(controls[i].vk&&k==WPARAM(controls[i].vk)){
        if(keyDown[i]!=down){keyDown[i]=down;press(controls[i].key,down);}
        return 0;
      }
      break;
    }
    case WM_MOUSEWHEEL:turn(-GET_WHEEL_DELTA_WPARAM(k)/WHEEL_DELTA);return 0;
    case WM_KILLFOCUS:case WM_CANCELMODE:allUp();return 0;
    case WM_CLOSE:KillTimer(h,1);allUp();DestroyWindow(h);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(h,msg,k,l);
}
HANDLE profile(bool selfCheck){
  if(!selfCheck){
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(n==0||n>=32768)return INVALID_HANDLE_VALUE;
    auto slash=wcsrchr(path,L'\\');
    if(!slash)return INVALID_HANDLE_VALUE;
    *slash=L'\0';
    if(!SetCurrentDirectoryW(path))return INVALID_HANDLE_VALUE;
  }
  bool made=CreateDirectoryW(L"LOZ5I3I4-VirtualSD",nullptr);
  if(!made&&GetLastError()!=ERROR_ALREADY_EXISTS)return INVALID_HANDLE_VALUE;
  DWORD attr=GetFileAttributesW(L"LOZ5I3I4-VirtualSD");
  if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT)||!(attr&FILE_ATTRIBUTE_DIRECTORY))
    return INVALID_HANDLE_VALUE;
  if(made){
    // These are simulated profiles from an empty virtual card, never copied
    // from the Windows user's radio. They are only seeded on first launch.
    auto put=[](const wchar_t* path,const uint8_t* bytes,DWORD n){
      HANDLE h=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
      if(h==INVALID_HANDLE_VALUE)return false;
      DWORD got=0;
      bool ok=WriteFile(h,bytes,n,&got,nullptr)&&got==n;
      CloseHandle(h);return ok;
    };
    if(!CreateDirectoryW(L"LOZ5I3I4-VirtualSD\\RADIO",nullptr)||
       !CreateDirectoryW(L"LOZ5I3I4-VirtualSD\\MODELS",nullptr)||
       !put(L"LOZ5I3I4-VirtualSD\\RADIO\\radio.yml",seed_radio,sizeof(seed_radio))||
       !put(L"LOZ5I3I4-VirtualSD\\MODELS\\labels.yml",seed_labels,sizeof(seed_labels))||
       !put(L"LOZ5I3I4-VirtualSD\\MODELS\\model1.yml",seed_model,sizeof(seed_model)))return INVALID_HANDLE_VALUE;
  }
  // Re-use only a directory initialized as simulator storage. Hold an
  // exclusive handle to prevent simultaneous writers in this directory.
  return CreateFileW(L"LOZ5I3I4-VirtualSD\\LOZ5I3I4-SIMULATOR",GENERIC_READ|GENERIC_WRITE,0,
                     nullptr,made?CREATE_NEW:OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
}
}
int display(bool selfCheck){
  testing=selfCheck;
  HANDLE lock=profile(selfCheck);
  if(lock==INVALID_HANDLE_VALUE){
    if(!testing)MessageBoxW(nullptr,L"请先完整解压到可写的本地文件夹，确认模拟器没有重复运行，并保留配套的 LOZ5I3I4-VirtualSD 文件夹。",
       L"LOZ5I3I4  /  本地模拟器",MB_OK|MB_ICONINFORMATION);
    return 3;
  }
  SetProcessDPIAware();
  HINSTANCE app=GetModuleHandleW(nullptr);
  WNDCLASSW wc{};wc.style=CS_HREDRAW|CS_VREDRAW;wc.hInstance=app;
  wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpfnWndProc=handler;
  wc.lpszClassName=L"LozMk3NativeDemo";
  if(!RegisterClassW(&wc)){CloseHandle(lock);return 4;}
  RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
  double scale=std::min(1.,std::min((work.right-work.left-32.)/W,(work.bottom-work.top-65.)/H));
  scale=std::max(.65,scale);
  RECT r{0,0,int(W*scale+.5),int(H*scale+.5)};
  AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
  win=CreateWindowExW(0,wc.lpszClassName,L"LOZ5I3I4   /   TX16S MK3   ·   模拟数据   ·   无射频",
    WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,
    nullptr,nullptr,app,nullptr);
  if(!win){CloseHandle(lock);return 5;}
  layout(win);
  auto screen=GetDC(win);
  dc=CreateCompatibleDC(screen);
  BITMAPINFO out{};out.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
  out.bmiHeader.biWidth=W;out.bmiHeader.biHeight=-H;
  out.bmiHeader.biPlanes=1;out.bmiHeader.biBitCount=32;out.bmiHeader.biCompression=BI_RGB;
  image=CreateDIBSection(screen,&out,DIB_RGB_COLORS,&bits,nullptr,0);
  ReleaseDC(win,screen);
  if(!image||!bits||!dc){CloseHandle(lock);return 6;}
  auto old=SelectObject(dc,image);
  logo=font(L"Arial Black",29,900,true);
  label=font(L"Microsoft YaHei UI",15,400);
  button=font(L"Microsoft YaHei UI",16,600);
  heading=font(L"Microsoft YaHei UI",18,600);
  small=font(L"Microsoft YaHei UI",14,500);
  if(!SetTimer(win,1,33,nullptr)){CloseHandle(lock);return 7;}
  startTime=GetTickCount64();
  start();
  if(!testing){ShowWindow(win,SW_SHOW);UpdateWindow(win);}
  MSG msg;
  while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
  stop();
  SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);
  for(auto f:{heading,button,small,label,logo})DeleteObject(f);
  CloseHandle(lock);
  return result;
}
}

