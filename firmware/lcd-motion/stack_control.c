#include "stack_control.h"
#include <string.h>

enum { READY_GAP=2500, READY_TIMEOUT=1000, SPEECH_TIMEOUT=20000,
       POLL_TIMEOUT=1800, MUSE_TIMEOUT=42000, AUDIO_TIMEOUT=20000,
       IDLE_GAP=90000, AUDIO_GAP=420 };
static bool due(uint32_t now,uint32_t at) { return (now-at)<UINT32_C(0x80000000); }
static uint32_t new_id(sc *s) { if (++s->serial==0) ++s->serial; return s->serial; }
static void phase(sc *s,sc_phase p,sc_info info) {
 if (s->phase!=p || info!=SC_INFO_NONE) {
  s->phase=p; if(s->io.status) s->io.status(s->io.ctx,p,info);
 }
}
static void mic_stop(sc *s) {
 if(s->mic_on) { s->mic_on=false; (void)s->io.mic(s->io.ctx,false); }
}
static void abort_io(sc *s) {
 mic_stop(s);
 uint32_t net=s->active_net, audio=s->active_audio;
 s->active_net=0;s->active_audio=0;s->turn_active=false;
 if(net) s->io.cancel_net(s->io.ctx,net);
 if(audio) s->io.stop_say(s->io.ctx,audio);
}
static bool hex16(const char *p) {
 for(size_t i=0;i<SC_TOKEN_LEN;++i) {
  unsigned char c=(unsigned char)p[i];
  if(!((c>='0'&&c<='9')||(c>='a'&&c<='f'))) return false;
 }
 return true;
}
static void wait_pc(sc *s,uint32_t now,sc_info info) {
 abort_io(s);s->ready=false;s->conversation=false;
 s->next=now;phase(s,s->muted?SC_OFF:SC_WAIT_PC,info);
}
static void rearm(sc *s, sc_phase next, uint32_t now, uint32_t ms, sc_info info) {
 s->next=now+ms;s->rearm_phase=next;phase(s,SC_REARM,info);
}
static void resume(sc *s,uint32_t now,uint32_t ms,sc_info info) {
 if(s->muted) phase(s,SC_OFF,info);
 else if(!s->ready) wait_pc(s,now,info);
 else rearm(s,s->conversation?SC_LISTENING:SC_STANDBY,now,ms,info);
}
static void begin_conversation(sc *s,uint32_t now) {
 memset(s->session_id,0,sizeof s->session_id);s->io.session(s->io.ctx,s->session_id);
 if(!hex16(s->session_id)||s->session_id[16]) {
  s->conversation=false;s->start_pending=false;resume(s,now,250,SC_INFO_LINK);return;
 }
 s->start_pending=false;s->conversation=true;s->last_turn=now;
 resume(s,now,0,SC_INFO_NONE);
}
static bool launch(sc *s,sc_job j,const uint8_t *pcm,size_t bytes,uint32_t now,uint32_t timeout) {
 uint32_t id=new_id(s);
 if(!s->io.net(s->io.ctx,j,id,s->session_id,s->turn_id,pcm,bytes)) return false;
 s->active_net=id;s->request=j;s->deadline=now+timeout;
 return true;
}
/* Validates UTF-8, excluding C0/C1 controls, surrogates and non-Unicode scalars. */
static bool text_ok(const unsigned char *p,size_t n) {
 for(size_t i=0;i<n;) {
  uint32_t cp=p[i++], low;
  unsigned rest;
  if(cp<0x80U) { if(cp<0x20U || cp==0x7fU) return false;continue; }
  if(cp>=0xc2U&&cp<=0xdfU){cp&=0x1fU;rest=1;low=0xa0U;}
  else if(cp>=0xe0U&&cp<=0xefU){cp&=0x0fU;rest=2;low=0x800U;}
  else if(cp>=0xf0U&&cp<=0xf4U){cp&=7U;rest=3;low=0x10000U;}
  else return false;
  if(n-i<rest)return false;
  for(unsigned k=0;k<rest;++k) {
   const uint32_t x=p[i++];
   if((x&0xc0U)!=0x80U)return false;
   cp=(cp<<6)|(x&0x3fU);
  }
  if(cp<low||cp>0x10ffffU||(cp>=0xd800U&&cp<=0xdfffU))return false;
 }
 return n>0&&n<SC_TEXT_CAP;
}
static void talk(sc *s,const unsigned char *p,size_t n,bool fast,uint32_t now) {
 if(!text_ok(p,n)) {
  if(fast){s->next=now;phase(s,SC_THINKING,SC_INFO_AUDIO);}
  else resume(s,now,AUDIO_GAP,SC_INFO_AUDIO);
  return;
 }
 char text[SC_TEXT_CAP];
 memcpy(text,p,n);text[n]='\0';
 uint32_t id=new_id(s);
 if(s->io.say(s->io.ctx,id,text)){
  s->active_audio=id;s->deadline=now+AUDIO_TIMEOUT;
  phase(s,fast?SC_FAST:SC_SPEAKING,SC_INFO_NONE);
 }else if(fast){s->next=now;phase(s,SC_THINKING,SC_INFO_AUDIO);}
 else resume(s,now,AUDIO_GAP,SC_INFO_AUDIO);
}
bool sc_init(sc *s,const sc_io *io,uint32_t now) {
 if(!s||!io||!io->mic||!io->net||!io->cancel_net||!io->say||!io->stop_say||!io->session)return false;
 memset(s,0,sizeof *s);s->io=*io;s->next=now;
 s->phase=SC_WAIT_PC;if(io->status)io->status(io->ctx,SC_WAIT_PC,SC_INFO_NONE);
 return true;
}
void sc_link(sc *s,bool connected,uint32_t now) {
 if(s->connected==connected)return;
 s->connected=connected;
 wait_pc(s,now,connected?SC_INFO_NONE:SC_INFO_LINK);
}
void sc_head_tap(sc *s,uint32_t now) {
 if(!s->muted && (s->conversation||s->start_pending))return;
 abort_io(s);s->muted=false;s->start_pending=true;
 if(s->ready&&s->connected)begin_conversation(s,now);
 else {phase(s,SC_WAIT_PC,SC_INFO_NONE);s->next=now;}
}
void sc_screen_tap(sc *s,uint32_t now) {
 if(!s->muted){
  s->muted=true;s->conversation=false;s->start_pending=false;abort_io(s);phase(s,SC_OFF,SC_INFO_NONE);
 }else{
  s->muted=false;s->conversation=false;s->start_pending=false;
  resume(s,now,100,SC_INFO_NONE);
 }
}
static void network_failed(sc *s,sc_job j,uint32_t now,sc_info info) {
 if(j==SC_READY){s->next=now+READY_GAP;return;}
 if(j==SC_POLL&&s->turn_active){
  s->next=now+250;phase(s,SC_THINKING,info);return;
 }
 wait_pc(s,now,info);s->next=now+500;
}
void sc_tick(sc *s,uint32_t now) {
 if(s->muted||!s->connected)return;
 if(s->turn_active&&due(now,s->turn_started+MUSE_TIMEOUT)){
  abort_io(s);resume(s,now,AUDIO_GAP,SC_INFO_TIMEOUT);return;
 }
 if(s->active_net&&due(now,s->deadline)){
  const uint32_t id=s->active_net;const sc_job j=s->request;
  s->active_net=0;s->io.cancel_net(s->io.ctx,id);
  network_failed(s,j,now,SC_INFO_TIMEOUT);return;
 }
 if(s->active_audio&&due(now,s->deadline)){
  const uint32_t id=s->active_audio;s->io.stop_say(s->io.ctx,id);
  sc_audio_done(s,id,false,now);return;
 }
 if(s->active_net||s->active_audio)return;
 if(!s->ready){
  if(due(now,s->next)&&!launch(s,SC_READY,NULL,0,now,READY_TIMEOUT))s->next=now+READY_GAP;
  return;
 }
 if(s->phase==SC_LISTENING&&due(now,s->last_turn+IDLE_GAP)){
  s->conversation=false;mic_stop(s);resume(s,now,100,SC_INFO_NONE);return;
 }
 if(!due(now,s->next))return;
 if(s->phase==SC_REARM){
  if(s->io.mic(s->io.ctx,true)){s->mic_on=true;phase(s,s->rearm_phase,SC_INFO_NONE);}
  else rearm(s,s->rearm_phase,now,500,SC_INFO_AUDIO);
 }else if(s->phase==SC_THINKING){
  if(!launch(s,SC_POLL,NULL,0,now,POLL_TIMEOUT))s->next=now+250;
 }
}
bool sc_clip(sc *s,const uint8_t *pcm,size_t bytes,uint32_t now) {
 if(!s->mic_on||s->active_net||s->active_audio||!pcm||bytes!=SC_PCM_BYTES||
    (s->phase!=SC_LISTENING&&s->phase!=SC_STANDBY))return false;
 const sc_job j=s->conversation?SC_HEAR:SC_WAKE;
 mic_stop(s);
 if(!launch(s,j,pcm,bytes,now,SPEECH_TIMEOUT)){
  wait_pc(s,now,SC_INFO_LINK);s->next=now+500;return false;
 }
 phase(s,j==SC_HEAR?SC_RECOGNIZING:SC_CHECK_NAME,SC_INFO_NONE);return true;
}
void sc_http(sc *s,uint32_t id,int status,const void *body,size_t bytes,uint32_t now) {
 if(!id||id!=s->active_net||s->muted)return;
 const sc_job j=s->request;s->active_net=0;
 const unsigned char *p=body;
 if(!p&&bytes){network_failed(s,j,now,SC_INFO_LINK);return;}
 if(j==SC_READY){
  if(status==200&&bytes==6&&!memcmp(p,"wake-1",6)){
   s->ready=true;
   if(s->start_pending)begin_conversation(s,now);
   else resume(s,now,0,SC_INFO_NONE);
  }else s->next=now+READY_GAP;
 }else if(j==SC_WAKE){
  if(status==200&&bytes==4&&!memcmp(p,"wake",4))begin_conversation(s,now);
  else if(status==204||status==409)resume(s,now,status==409?280U:65U,SC_INFO_NONE);
  else network_failed(s,j,now,SC_INFO_LINK);
 }else if(j==SC_HEAR){
  if(status==204||status==409)resume(s,now,status==409?350U:60U,SC_INFO_NONE);
  else if(status==200&&text_ok(p,bytes)){s->last_turn=now;talk(s,p,bytes,false,now);}
  else if(status==202&&bytes>=17&&bytes<17+SC_TEXT_CAP&&hex16((const char *)p)&&p[16]=='\n'){
   memcpy(s->turn_id,p,16);s->turn_id[16]='\0';
   s->turn_started=now;s->last_turn=now;s->turn_active=true;
   if(bytes>17)talk(s,p+17,bytes-17,true,now);
   else{s->next=now;phase(s,SC_THINKING,SC_INFO_NONE);}
  }else network_failed(s,j,now,SC_INFO_LINK);
 }else{
  if(status==204||status==409){s->next=now+200;}
  else if(status==200&&text_ok(p,bytes)){
   s->turn_active=false;s->last_turn=now;talk(s,p,bytes,false,now);
  }else if(status==404||status==400||status==403){
   s->turn_active=false;resume(s,now,AUDIO_GAP,SC_INFO_LINK);
  }else network_failed(s,j,now,SC_INFO_LINK);
 }
}
void sc_audio_done(sc *s,uint32_t id,bool played,uint32_t now) {
 if(!id||id!=s->active_audio||s->muted)return;
 s->active_audio=0;
 if(s->phase==SC_FAST) {
  s->next=now;phase(s,SC_THINKING,played?SC_INFO_NONE:SC_INFO_AUDIO);
 }else{
  s->last_turn=now;resume(s,now,AUDIO_GAP,played?SC_INFO_NONE:SC_INFO_AUDIO);
 }
}
