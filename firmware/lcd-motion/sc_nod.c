#include "sc_nod.h"
enum { MARGIN=50, NOD=25, STEP_MS=360, PERIOD=9000 };
bool sc_nod_begin(sc_nod*s,uint32_t now,bool certified,int yaw,int pitch,int ymin,int ymax,int pmin,int pmax){
 if(!s || !certified || s->phase || (s->seen && now-s->last<PERIOD))return false;
 if(ymin < -1280 || ymax>1280 || pmin<0 || pmax>900 ||
    ymin>=ymax || pmin>=pmax || yaw<ymin+MARGIN||yaw>ymax-MARGIN ||
    pitch<pmin+MARGIN||pitch>pmax-MARGIN)return false;
 int p=pitch+NOD;
 if(p>pmax-MARGIN)p=pitch-NOD;
 if(p<pmin+MARGIN||p>pmax-MARGIN)return false;
 s->yaw=yaw;s->pitch=pitch;s->target=p;s->last=now;s->time=now;
 s->seen=true;s->phase=1;return true;
}
sc_nod_action sc_nod_step(sc_nod*s,uint32_t now,bool safe){
 sc_nod_action a={0,0,SC_NOD_NONE};
 if(!s||!s->phase)return a;
 if(!safe){s->phase=0;a.cmd=SC_NOD_STOP;return a;}
 a.yaw=s->yaw;
 if(s->phase==1){s->phase=2;s->time=now;a.pitch=s->target;a.cmd=SC_NOD_OUT;}
 else if(now-s->time>=STEP_MS){
  if(s->phase==2){s->phase=3;s->time=now;a.pitch=s->pitch;a.cmd=SC_NOD_RETURN;}
  else{s->phase=0;a.cmd=SC_NOD_RELEASE;}
 }
 return a;
}
