#include "JollyBridge.h"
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
static uint32_t drawnEpoch=0;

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

struct transfer {
  bool begun=false;
  bool swap=false;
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
  M5.Display.pushImage(x,y,n,1,row);
}
static void border(transfer& out) {
  out.begin();
  constexpr uint16_t ivory=0xf79e;
  M5.Display.fillRect(0,0,JOLLY_LCD_W,JOLLY_Y,ivory);
  M5.Display.fillRect(0,JOLLY_Y+JOLLY_S,JOLLY_LCD_W,JOLLY_LCD_H-JOLLY_Y-JOLLY_S,ivory);
  M5.Display.fillRect(0,JOLLY_Y,JOLLY_X,JOLLY_S,ivory);
  M5.Display.fillRect(JOLLY_X+JOLLY_S,JOLLY_Y,JOLLY_LCD_W-JOLLY_X-JOLLY_S,JOLLY_S,ivory);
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
    if(!drawn||drawnEpoch!=version){
      jl_init(&scene);
      border(out);
      drawn=true;drawnEpoch=version;
    }
    jl_step(&scene,millis(),static_cast<jl_mode>(bits&0xffu),uint8_t(bits>>8),push_line,&out);
  }
  xSemaphoreGive(drawMutex);
}
