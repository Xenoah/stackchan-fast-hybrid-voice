#include "stack_control.h"
#include "stack_capture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t pcm[SC_PCM_BYTES];
static sc_capture capture;
typedef struct {
 bool mic, audio, net, fail_net, fail_audio, fail_mic;
 uint32_t id;
 sc_job job;
 sc_info info;
 char spoken[SC_TEXT_CAP];
 unsigned nc, ac, mc, cancels, stops;
} mock;
static bool mic(void *p,bool on){
 mock *m=p;
 assert(!on||(!m->audio&&!m->net));
 if(on&&m->fail_mic)return false;
 m->mic=on;++m->mc;return true;
}
static bool net(void *p,sc_job j,uint32_t id,const char *session,const char *turn,const uint8_t *data,size_t n){
 mock *m=p;
 assert(!m->net&&!m->mic&&!m->audio);
 if(j==SC_HEAR||j==SC_POLL)assert(strlen(session)==16);
 if(j==SC_POLL)assert(!strcmp(turn,"a1bbccc0deadbeef"));
 if(j==SC_HEAR||j==SC_WAKE)assert(data==pcm && n==SC_PCM_BYTES);
 else assert(!data&&!n);
 if(m->fail_net)return false;
 m->net=true;m->id=id;m->job=j;++m->nc;return true;
}
static void cancel(void *p,uint32_t id){mock *m=p;assert(m->net&&m->id==id);m->net=false;++m->cancels;}
static bool say(void *p,uint32_t id,const char *txt){
 mock *m=p;assert(!m->net&&!m->mic&&!m->audio);
 if(m->fail_audio)return false;
 m->audio=true;m->id=id;++m->ac;strcpy(m->spoken,txt);return true;
}
static void stop(void *p,uint32_t id){mock *m=p;assert(m->audio&&m->id==id);m->audio=false;++m->stops;}
static void status(void *p,sc_phase stage,sc_info reason){mock *m=p;(void)stage;m->info=reason;}
static void sess(void *p,char id[17]){(void)p;memcpy(id,"0011223344556677",17);}
static void init(sc *s,mock *m,uint32_t now){
 memset(m,0,sizeof *m);
 sc_io io={m,mic,net,cancel,say,stop,status,sess};assert(sc_init(s,&io,now));
 sc_link(s,true,now);
 sc_tick(s,now);assert(m->net&&m->job==SC_READY);
}
static void reply(sc *s,mock *m,int status_code,const char *body,uint32_t now){
 assert(m->net);m->net=false;
 sc_http(s,m->id,status_code,body,body?strlen(body):0,now);
}
static void done(sc *s,mock *m,bool played,uint32_t now){
 assert(m->audio);m->audio=false;sc_audio_done(s,m->id,played,now);
}
static void ready(sc *s,mock *m,uint32_t now){
 reply(s,m,200,"wake-1",now);sc_tick(s,now);
 assert(s->phase==SC_STANDBY&&m->mic);
}
static void direct(sc *s,mock *m,uint32_t now){
 init(s,m,now);ready(s,m,now);sc_head_tap(s,now);sc_tick(s,now);
 assert(s->phase==SC_LISTENING&&m->mic);
}
static void full_turn(void){
 sc s;mock m;init(&s,&m,0);ready(&s,&m,1);
 assert(!sc_clip(&s,pcm,1,2));assert(sc_clip(&s,pcm,sizeof pcm,3)&&m.job==SC_WAKE);
 reply(&s,&m,204,NULL,4);sc_tick(&s,69);assert(s.phase==SC_STANDBY);
 assert(sc_clip(&s,pcm,sizeof pcm,70)&&m.job==SC_WAKE);
 reply(&s,&m,200,"wake",80);sc_tick(&s,80);assert(s.phase==SC_LISTENING);
 assert(sc_clip(&s,pcm,sizeof pcm,81)&&m.job==SC_HEAR);
 reply(&s,&m,202,"a1bbccc0deadbeef\n先に一言。",120);
 assert(s.phase==SC_FAST&&m.audio&&!m.mic);sc_tick(&s,300);assert(!m.net);
 done(&s,&m,true,500);sc_tick(&s,500);assert(m.net&&m.job==SC_POLL);
 reply(&s,&m,204,NULL,501);sc_tick(&s,700);assert(!m.net);
 sc_tick(&s,701);assert(m.net);
 reply(&s,&m,200,"本回答です。",707);assert(m.audio&&!strcmp(m.spoken,"本回答です。"));
 done(&s,&m,true,900);sc_tick(&s,1319);assert(!m.mic);
 sc_tick(&s,1320);assert(m.mic&&s.phase==SC_LISTENING);
 sc_tick(&s,90900);sc_tick(&s,91000);assert(m.mic&&s.phase==SC_STANDBY);
}
static void mute_and_stale(void){
 sc s;mock m;direct(&s,&m,100);
 assert(sc_clip(&s,pcm,sizeof pcm,102));uint32_t gone=m.id;
 sc_screen_tap(&s,103);assert(s.phase==SC_OFF&&!m.net&&!m.mic&&m.cancels==1);
 sc_http(&s,gone,200,"hi",2,104);assert(!m.audio);
 sc_head_tap(&s,105);sc_tick(&s,105);assert(m.mic&&s.phase==SC_LISTENING);
 assert(sc_clip(&s,pcm,sizeof pcm,106));
 reply(&s,&m,200,"こんにちは。",107);assert(m.audio);
 gone=m.id;sc_screen_tap(&s,110);assert(m.stops==1&&!m.audio&&s.phase==SC_OFF);
 sc_audio_done(&s,gone,true,111);assert(s.phase==SC_OFF);
 sc_screen_tap(&s,112);sc_tick(&s,212);assert(s.phase==SC_STANDBY);
 sc_link(&s,false,300);assert(!m.mic&&s.phase==SC_WAIT_PC);
}
static void recovery(void){
 sc s;mock m;init(&s,&m,0);sc_tick(&s,1000);assert(m.cancels==1);
 sc_head_tap(&s,1010);sc_tick(&s,1010);assert(m.net&&m.job==SC_READY);
 reply(&s,&m,200,"wake-1",1011);m.fail_mic=true;sc_tick(&s,1011);assert(!m.mic);
 m.fail_mic=false;sc_tick(&s,1511);assert(m.mic&&s.phase==SC_LISTENING);
 assert(sc_clip(&s,pcm,sizeof pcm,1512));reply(&s,&m,202,"g1bbccc0deadbeef\ninvalid",1513);
 assert(s.phase==SC_WAIT_PC&&m.info==SC_INFO_LINK);sc_tick(&s,2013);assert(m.net);
 reply(&s,&m,200,"wake-1",2014);sc_tick(&s,2014);assert(s.phase==SC_STANDBY);
}
static void timeouts(void){
 sc s;mock m;direct(&s,&m,0);
 assert(sc_clip(&s,pcm,sizeof pcm,1));
 reply(&s,&m,202,"a1bbccc0deadbeef\n",2);assert(!m.audio&&s.phase==SC_THINKING);
 sc_tick(&s,2);assert(m.net);sc_tick(&s,1802);assert(!m.net&&m.cancels==1);
 sc_tick(&s,2052);assert(m.net);sc_tick(&s,42002);assert(!m.net&&m.cancels==2);
 assert(s.phase==SC_REARM&&m.info==SC_INFO_TIMEOUT);
 sc_tick(&s,42422);assert(m.mic);
 assert(sc_clip(&s,pcm,sizeof pcm,42423));reply(&s,&m,200,"返事。",42424);
 sc_tick(&s,62424);assert(m.stops==1&&!m.audio&&s.phase==SC_REARM);
}
static void bad_text(void){
 sc s;mock m;direct(&s,&m,0);
 assert(sc_clip(&s,pcm,sizeof pcm,1));
 reply(&s,&m,202,"a1bbccc0deadbeef\n\xed\xa0\x80",2);assert(!m.audio&&s.phase==SC_THINKING);
 sc_tick(&s,2);reply(&s,&m,200,"適切な返事。",3);assert(m.audio);
}
static void wrap(void){
 sc s;mock m;const uint32_t origin=UINT32_MAX-25U;
 direct(&s,&m,origin);assert(sc_clip(&s,pcm,sizeof pcm,origin+1U));
 reply(&s,&m,200,"ok",origin+2U);done(&s,&m,true,origin+3U);
 sc_tick(&s,origin+422U);assert(!m.mic);
 sc_tick(&s,origin+423U);assert(m.mic);
}
static void capture_test(void){
 int16_t z[SC_FRAME_SAMPLES],v[SC_FRAME_SAMPLES];
 for(size_t i=0;i<SC_FRAME_SAMPLES;++i){z[i]=450;v[i]=i%2?500:-500;}
 sc_capture_reset(&capture);assert(!sc_capture_voiced(z)&&sc_capture_voiced(v));
 for(unsigned i=0;i<80;++i)assert(!sc_capture_frame(&capture,z));
 assert(capture.used==2);
 assert(!sc_capture_frame(&capture,v));
 for(unsigned i=0;i<6;++i)assert(!sc_capture_frame(&capture,z));
 assert(capture.used==0);
 assert(!sc_capture_frame(&capture,z));assert(!sc_capture_frame(&capture,z));
 assert(!sc_capture_frame(&capture,v));assert(!sc_capture_frame(&capture,v));
 for(unsigned i=0;i<5;++i)assert(!sc_capture_frame(&capture,z));
 assert(sc_capture_frame(&capture,z)&&capture.used==10);
 assert(capture.pcm[6400]==0x0c&&capture.pcm[6401]==0xfe);
 assert(capture.pcm[SC_PCM_BYTES-1]==0);
 assert(!sc_capture_frame(&capture,z));
 sc_capture_reset(&capture);
 for(unsigned i=0;i<39;++i)assert(!sc_capture_frame(&capture,v));
 assert(sc_capture_frame(&capture,v)&&capture.used==40);
}
int main(void) {
 full_turn();mute_and_stale();recovery();timeouts();bad_text();wrap();capture_test();
 puts("PASS 7 groups: full turn, mute+stale, recovery, timeouts, UTF-8, clock wrap, PCM/VAD");return 0;
}
