#include "sc_rgb_status.h"
#include <assert.h>
#include <stdio.h>
static unsigned packed(sc_rgb c){return ((unsigned)c.r<<16)|((unsigned)c.g<<8)|c.b;}
int main(void){
 const sc_rgb standby=sc_led_color(SC_LED_STANDBY);
 const sc_rgb listen=sc_led_color(SC_LED_LISTENING);
 const sc_rgb think=sc_led_color(SC_LED_THINKING);
 const sc_rgb speak=sc_led_color(SC_LED_SPEAKING);
 const sc_rgb muted=sc_led_color(SC_LED_MUTED);
 assert(standby.b>standby.g&&standby.r==0);
 assert(listen.g>standby.g&&listen.b>standby.b&&listen.r==0);
 assert(think.r>think.g&&think.g>think.b);
 assert(speak.g>speak.r&&speak.g>speak.b);
 assert(muted.r>0&&muted.g==0&&muted.b==0);
 for(int a=0;a<SC_LED_COUNT;++a){
  assert(packed(sc_led_color((sc_led_state)a))!=0);
  for(int b=a+1;b<SC_LED_COUNT;++b)
   assert(packed(sc_led_color((sc_led_state)a))!=packed(sc_led_color((sc_led_state)b)));
 }
 assert(packed(sc_led_color(SC_LED_COUNT))==0);
 puts("Physical RGB LED state color policy: OK");
}
