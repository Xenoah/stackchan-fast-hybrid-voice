#include <assert.h>
#include <stdio.h>
#include "sc_nod.h"
int main(void){
 sc_nod s={0};
 assert(!sc_nod_begin(&s,100,false,0,200,-600,600,0,500));
 assert(!sc_nod_begin(&s,100,true,-600,200,-600,600,0,500));
 assert(!sc_nod_begin(&s,100,true,0,200,-600,600,0,901));
 assert(sc_nod_begin(&s,100,true,0,200,-600,600,0,500));
 sc_nod_action a=sc_nod_step(&s,100,true);
 assert(a.cmd==SC_NOD_OUT && a.yaw==0 && a.pitch==225);
 assert(sc_nod_step(&s,459,true).cmd==SC_NOD_NONE);
 a=sc_nod_step(&s,460,true);
 assert(a.cmd==SC_NOD_RETURN && a.pitch==200);
 assert(sc_nod_step(&s,819,true).cmd==SC_NOD_NONE);
 assert(sc_nod_step(&s,820,true).cmd==SC_NOD_RELEASE);
 assert(!sc_nod_begin(&s,9099,true,0,449,-600,600,0,500));
 assert(sc_nod_begin(&s,9100,true,0,449,-600,600,0,500));
 a=sc_nod_step(&s,9100,true); assert(a.pitch==424);
 assert(sc_nod_step(&s,9101,false).cmd==SC_NOD_STOP);
 assert(sc_nod_step(&s,9200,true).cmd==SC_NOD_NONE);
 puts("Nod planner: guards, signed limit fallback, cancellation, rate limit PASS");
}
