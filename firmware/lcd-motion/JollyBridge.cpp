#include "JollyBridge.h"
#include "sc_bubble.h"
#include <cstring>
#include <M5Unified.h>
#include <Avatar.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
extern "C" {
#include "jolly_lcd.h"
}

// Single atomic snapshot: bit 16 enable, 8..15 PCM amplitude, 0..7 mode.
static std::atomic<uint32_t> voiceState{0};
static std::atomic<bool> menuPaused{false};
static std::atomic<uint32_t> screenEpoch{0};
static StaticSemaphore_t mutexMem;
static SemaphoreHandle_t drawMutex=nullptr;
static jl scene{};
static bool drawn=false;
static int cameraStep=0, drawnStep=-1; // one actor, no additional task
static uint32_t cameraTick=0;
static constexpr uint8_t ease[7]={0,7,26,50,74,93,100};
static uint32_t drawnEpoch=0;
static char bubble[2][105]={{0}}, bubbleSnapshot[2][105]={{0}};
static portMUX_TYPE bubbleLock=portMUX_INITIALIZER_UNLOCKED;
static uint32_t bubbleSeq=0, drawnBubbleSeq=0;
static bool bubbleVisible=false;
constexpr int kBubbleY=190;

void jolly_bridge_init() {
  drawMutex=xSemaphoreCreateMutexStatic(&mutexMem);
}
void jolly_mode(bool enabled,uint8_t mode,uint8_t pcm) {
  const auto bits=(enabled?0x10000u:0u)|(uint32_t(pcm)<<8)|mode;
  voiceState.store(bits,std::memory_order_relaxed);
}
void jolly_pause_begin() {
  menuPaused.store(true,std::memory_order_release);
  if(drawMutex) xSemaphoreTake(drawMutex,portMAX_DELAY);
}
void jolly_pause_end() {
  if(drawMutex) xSemaphoreGive(drawMutex);
}
void jolly_resume() {
  screenEpoch.fetch_add(1,std::memory_order_relaxed);
  menuPaused.store(false,std::memory_order_release);
}

void jolly_bubble(const char* text){
  if(!drawMutex)return;
  char next[2][105];
  sc_bubble_wrap(text,next);
  portENTER_CRITICAL(&bubbleLock);
  if(std::memcmp(next,bubble,sizeof bubble)!=0){
    std::memcpy(bubble,next,sizeof bubble);
    ++bubbleSeq;
  }
  portEXIT_CRITICAL(&bubbleLock);
}

struct transfer {
  bool begun=false;
  bool swap=false;
  int x0=0,y0=0,w=320,h=240;
  bool bubbleShown=false;
  void begin() {
    if(begun) return;
    begun=true;
    M5.Display.startWrite();
    swap=M5.Display.getSwapBytes();
    M5.Display.setSwapBytes(true); // Input rows are native numeric RGB565 words.
  }
  ~transfer() {
    if(!begun)return;
    M5.Display.waitDMA();
    M5.Display.setSwapBytes(swap);
    M5.Display.endWrite();
  }
};
static void push_line(void* cookie,int x,int y,int n,const uint16_t *row) {
  auto* out=static_cast<transfer*>(cookie);
  out->begin();
  // Synchronous pushImage, not pushImageDMA: renderer reuses its scanline next.
  if(!out->bubbleShown||y<kBubbleY)M5.Display.pushImage(x,y,n,1,row);
}
static void push_zoom_line(void* cookie,int x,int y,int n,const uint16_t *row) {
  auto* out=static_cast<transfer*>(cookie);
  const int x0=out->x0,y0=out->y0,w=out->w,h=out->h;
  if(w<=0||h<=0||n<=0||n>JOLLY_S||!row||y<y0||y>=y0+h||x>=x0+w||x+n<=x0)return;
  int left=x<x0?x0:x,right=x+n>x0+w?x0+w:x+n;
  auto ceil_div=[](int k,int q){return (k+q-1)/q;};
  int dx0=ceil_div((left-x0)*320,w),dx1=ceil_div((right-x0)*320,w);
  int dy0=ceil_div((y-y0)*240,h),dy1=ceil_div((y-y0+1)*240,h);
  static uint16_t line[320]; // single avatar draw task
  if(dx0<0||dx1>320||dx1<=dx0||dy0<0||dy1>240||dy1<=dy0)return;
  for(int dx=dx0;dx<dx1;dx++){
    const int src=x0+dx*w/320-x;
    if(src<0||src>=n)return;
    line[dx-dx0]=row[src];
  }
  out->begin();
  const int bottom=out->bubbleShown && dy1>kBubbleY?kBubbleY:dy1;
  for(int dy=dy0;dy<bottom;dy++)M5.Display.pushImage(dx0,dy,dx1-dx0,1,line);
}
static void border(transfer& out) {
  out.begin();
  constexpr uint16_t ivory=0xf79e;
  M5.Display.fillRect(0,0,JOLLY_LCD_W,JOLLY_Y,ivory);
  M5.Display.fillRect(0,JOLLY_Y+JOLLY_S,JOLLY_LCD_W,JOLLY_LCD_H-JOLLY_Y-JOLLY_S,ivory);
  M5.Display.fillRect(0,JOLLY_Y,JOLLY_X,JOLLY_S,ivory);
  M5.Display.fillRect(JOLLY_X+JOLLY_S,JOLLY_Y,JOLLY_LCD_W-JOLLY_X-JOLLY_S,JOLLY_S,ivory);
}

static void draw_bubble(transfer& out){
  out.begin();
  constexpr uint16_t paper=0xffde, ink=0x2966, edge=0xae17;
  M5.Display.fillRect(0,kBubbleY,320,240-kBubbleY,0xf79e);
  M5.Display.fillTriangle(147,197,155,190,163,197,edge);
  M5.Display.fillRoundRect(12,197,296,42,8,edge);
  M5.Display.fillRoundRect(13,198,294,40,7,paper);
  auto* prior=M5.Display.getFont();
  const auto style=M5.Display.getTextStyle();
  M5.Display.setFont(&fonts::lgfxJapanGothic_16);
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(ink,paper);
  M5.Display.setTextDatum(TL_DATUM);
  M5.Display.drawString(bubbleSnapshot[0],22,bubbleSnapshot[1][0]?200:207);
  if(bubbleSnapshot[1][0])M5.Display.drawString(bubbleSnapshot[1],22,218);
  M5.Display.setFont(prior);
  M5.Display.setTextStyle(style);
}
using m5avatar::Face;
using m5avatar::DrawContext;
extern "C" void __real__ZN8m5avatar4Face4drawEPNS_11DrawContextE(Face*,DrawContext*);
extern "C" void __wrap__ZN8m5avatar4Face4drawEPNS_11DrawContextE(Face* face,DrawContext* ctx) {
  if(!drawMutex){__real__ZN8m5avatar4Face4drawEPNS_11DrawContextE(face,ctx);return;}
  if(menuPaused.load(std::memory_order_acquire))return;
  // On this task never suspend with the display bus locked for menu handoff.
  // Zero wait also avoids a blocked/suspended draw task during menu transition.
  if(xSemaphoreTake(drawMutex,0)!=pdTRUE)return;
  if(menuPaused.load(std::memory_order_acquire)) {
    xSemaphoreGive(drawMutex); return;
  }
  const auto bits=voiceState.load(std::memory_order_relaxed);
  if((bits&0x10000u)==0 || M5.Display.width()!=JOLLY_LCD_W || M5.Display.height()!=JOLLY_LCD_H) {
    drawn=false;
    __real__ZN8m5avatar4Face4drawEPNS_11DrawContextE(face,ctx);
  }else{
    transfer out;
    const auto version=screenEpoch.load(std::memory_order_relaxed);
    const auto mode=static_cast<jl_mode>(bits&0xffu);
    const bool speaking=mode==JL_SPEAK;
    const uint32_t now=millis();
    const int target=speaking?6:0;
    if(cameraStep!=target && now-cameraTick>=65) {
      cameraStep+=target>cameraStep?1:-1;
      cameraTick=now;
    }
    const int t=ease[cameraStep];
    out.x0=91*t/100;out.y0=15*t/100;out.w=320-182*t/100;out.h=240-137*t/100;
    portENTER_CRITICAL(&bubbleLock);
    const uint32_t textVersion=bubbleSeq;
    if(drawnBubbleSeq!=textVersion)std::memcpy(bubbleSnapshot,bubble,sizeof bubbleSnapshot);
    portEXIT_CRITICAL(&bubbleLock);
    out.bubbleShown=bubbleSnapshot[0][0]!=0;
    const bool geometry=!drawn||drawnEpoch!=version||drawnStep!=cameraStep||(bubbleVisible&&!out.bubbleShown);
    if(geometry){
      if(!drawn||drawnEpoch!=version)jl_init(&scene); else jl_force_redraw(&scene);
      if(!cameraStep)border(out);
      else {
        auto x=[&](int a){return constrain(((a-out.x0)*320+out.w-1)/out.w,0,320);};
        auto y=[&](int a){return constrain(((a-out.y0)*240+out.h-1)/out.h,0,240);};
        constexpr uint16_t ivory=0xf79e;
        int l=x(48),r=x(272),top=y(8),btm=y(232);
        out.begin();
        if(top)M5.Display.fillRect(0,0,320,top,ivory);
        if(btm<240)M5.Display.fillRect(0,btm,320,240-btm,ivory);
        if(l)M5.Display.fillRect(0,top,l,btm-top,ivory);
        if(r<320)M5.Display.fillRect(r,top,320-r,btm-top,ivory);
      }
      drawn=true;drawnEpoch=version;drawnStep=cameraStep;
    }
    jl_step(&scene,now,mode,uint8_t(bits>>8),cameraStep?push_zoom_line:push_line,&out);
    if(out.bubbleShown&&(geometry||drawnBubbleSeq!=textVersion||!bubbleVisible))draw_bubble(out);
    drawnBubbleSeq=textVersion;
    bubbleVisible=out.bubbleShown;
  }
    xSemaphoreGive(drawMutex);
}
