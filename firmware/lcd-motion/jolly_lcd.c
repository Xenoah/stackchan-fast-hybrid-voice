#include "jolly_lcd.h"
#include <string.h>
#ifdef STACKCHAN_LCD_SYNTHETIC
#include "synthetic_asset.inc"
#else
#include "jolly_asset.inc"
#endif

unsigned jl_asset_size(void){return sizeof base+sizeof of+sizeof pack;}
void jl_init(jl *j){memset(j,0,sizeof *j);j->frame=0xffff;}
void jl_force_redraw(jl *j){j->force=true;}
static uint16_t choose(jl *j,uint32_t ms,jl_mode mode,uint8_t level){
 if(!j->started||mode!=j->mode){j->mode_since=ms;j->mode=mode;j->mouth_q8=0;}
 uint32_t t=ms-j->mode_since;
 if(mode==JL_IDLE)return (uint16_t)((t%3000u)*3u/100u);
 if(mode==JL_LISTEN)return (uint16_t)(180u+(t>=3000u?89u:t*3u/100u));
 /* Both opening transitions occupy about 100 ms in the provided clip.
    Map filtered playback PCM to those real mouth shapes, no fixed video speech. */
 unsigned dt=j->started?ms-j->last_ms:20u;
 if(dt>52)dt=52;
 unsigned aim=(unsigned)level*256u;
 int delta=(int)aim-(int)j->mouth_q8;
 int weight=delta>0?34:50;
 j->mouth_q8=(uint16_t)((int)j->mouth_q8 + delta*(int)(dt>(unsigned)weight?(unsigned)weight:dt)/weight);
 unsigned a=j->mouth_q8>>8;
 if(a<15)return 90u;
 if(a<110)return (uint16_t)(90u+18u+(a-15u)*7u/95u);
 return (uint16_t)(90u+41u+(a-110u)*8u/145u);
}
static void include_row(uint16_t f,int *first,int *last){
 if(f<270&&of[f]<of[f+1]){
  int lo=pack[of[f]]/JOLLY_S;
  unsigned p=of[f],end=of[f+1];
  int hi=lo;
  while(p+1<end){hi=pack[p]/JOLLY_S;p+=2u+pack[p+1];}
  if(lo<*first)*first=lo;
  if(hi>*last)*last=hi;
 }
}
bool jl_step(jl *j,uint32_t ms,jl_mode mode,uint8_t level,jl_push push,void *ctx){
 if(!j||!push)return false;
 uint16_t f=choose(j,ms,mode,level);
 j->last_ms=ms;
 const bool full=!j->started||j->force; j->force=false;
 if(f==j->frame&&!full)return false;
 int first=JOLLY_S,last=-1;
 if(full){first=0;last=JOLLY_S-1;}
 else{include_row(j->frame,&first,&last);include_row(f,&first,&last);}
 unsigned p=of[f],end=of[f+1];
 unsigned old=j->started?of[j->frame]:0,end_old=j->started?of[j->frame+1]:0;
 static uint16_t buf[JOLLY_S]; /* With DMA the adapter copies into one of its own buffers. */
 for(int y=first;y<=last;y++){
  unsigned at=(unsigned)y*JOLLY_S;
  unsigned lo=JOLLY_S,hi=0,from=p;
  if(full){lo=0;hi=JOLLY_S;}
  while(old<end_old&&pack[old]<at+JOLLY_S){
   unsigned x=pack[old]-at,n=pack[old+1];old+=2+n;
   if(x<lo)lo=x;
   if(x+n>hi)hi=x+n;
  }
  while(p<end&&pack[p]<at+JOLLY_S){
   unsigned x=pack[p]-at,n=pack[p+1];p+=2+n;
   if(x<lo)lo=x;
   if(x+n>hi)hi=x+n;
  }
  if(hi<=lo||hi>JOLLY_S)continue;
  memcpy(buf,base+at+lo,(hi-lo)*sizeof(uint16_t));
  while(from<p){
   unsigned x=pack[from]-at,n=pack[from+1];from+=2;
   if(x>=lo&&x+n<=hi&&from+n<=p)
    memcpy(buf+x-lo,pack+from,n*sizeof(uint16_t));
   from+=n;
  }
  push(ctx,JOLLY_X+(int)lo,JOLLY_Y+y,(int)(hi-lo),buf);
 }
 j->started=true;j->frame=f;
 return last>=first;
}
