#include "jolly_lcd.h"
#include <assert.h>
#include <stdio.h>
static uint16_t pixels[JOLLY_S][JOLLY_S];
static unsigned writes;
static void sink(void *ctx,int x,int y,int n,const uint16_t *row){
 (void)ctx;
 x-=JOLLY_X;y-=JOLLY_Y;
 assert(x>=0 && y>=0 && y<JOLLY_S && n>0 && x+n<=JOLLY_S);
 for(int i=0;i<n;++i)pixels[y][x+i]=row[i];
 ++writes;
}
int main(void){
 jl state;
 jl_init(&state);
 assert(jl_step(&state,0,JL_IDLE,0,sink,0));
 assert(writes==JOLLY_S);
 assert(!jl_step(&state,0,JL_IDLE,0,sink,0));
 jl_force_redraw(&state);
 assert(jl_step(&state,0,JL_IDLE,0,sink,0));
 assert(writes==2*JOLLY_S);
 assert(jl_step(&state,1500,JL_IDLE,0,sink,0));
 assert(pixels[10][5]==0xf800);
 assert(jl_step(&state,2000,JL_LISTEN,0,sink,0));
 assert(pixels[10][5]==0);
 assert(jl_step(&state,3400,JL_LISTEN,0,sink,0));
 assert(pixels[12][7]==0x001f);
 assert(jl_step(&state,3500,JL_SPEAK,0,sink,0));
 assert(pixels[12][7]==0);
 for(unsigned t=3520;t<=3720;t+=20)jl_step(&state,t,JL_SPEAK,100,sink,0);
 assert(pixels[11][6]==0x07e0);
 for(unsigned t=3740;t<=4000;t+=20)jl_step(&state,t,JL_SPEAK,240,sink,0);
 assert(pixels[11][6]==0xffe0);
 for(unsigned t=4020;t<=4400;t+=20)jl_step(&state,t,JL_SPEAK,0,sink,0);
 assert(pixels[11][6]==0);
 puts("LCD redraw, transitions and PCM mouth: OK");
}
