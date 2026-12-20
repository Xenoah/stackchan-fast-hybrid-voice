#include "stack_capture.h"
#include <string.h>
enum { BLOCK=320, GATE=90, MIN_BLOCKS=2, MIN_ACTIVE=2, TRAILING=6, PREROLL=2 };
_Static_assert(2U*SC_FRAME_SAMPLES*SC_CLIP_FRAMES==SC_PCM_BYTES,"fixed PCM size");
void sc_capture_reset(sc_capture *s) { memset(s,0,sizeof *s); }
bool sc_capture_voiced(const int16_t frame[SC_FRAME_SAMPLES]) {
 unsigned active=0;
 for(size_t b=0;b<SC_FRAME_SAMPLES;b+=BLOCK){
  int64_t sum=0, squares=0;
  for(size_t i=b;i<b+BLOCK;++i){int32_t v=frame[i];sum+=v;squares+=(int64_t)v*v;}
  if(BLOCK*squares-sum*sum>INT64_C(320)*BLOCK*GATE*GATE&&++active>=MIN_BLOCKS) return true;
 }
 return false;
}
bool sc_capture_frame(sc_capture *s,const int16_t frame[SC_FRAME_SAMPLES]) {
 if(s->complete) return false;
 const bool voiced=sc_capture_voiced(frame);
 const size_t stride=SC_FRAME_SAMPLES*2U;
 if(!s->started&&!voiced&&s->used==PREROLL){memmove(s->pcm,s->pcm+stride,stride);--s->used;}
 uint8_t *dst=s->pcm+s->used++*stride;
 for(size_t i=0;i<SC_FRAME_SAMPLES;++i){uint16_t v=(uint16_t)frame[i];dst[2*i]=(uint8_t)v;dst[2*i+1]=(uint8_t)(v>>8);}
 if(!s->started&&!voiced)return false;
 s->started=true;
 if(voiced){++s->active;s->quiet=0;}else ++s->quiet;
 if(s->quiet<TRAILING && s->used<SC_CLIP_FRAMES)return false;
 if(s->active<MIN_ACTIVE){ sc_capture_reset(s);return false; }
 memset(s->pcm+s->used*stride,0,SC_PCM_BYTES-s->used*stride);
 s->complete=true;return true;
}
