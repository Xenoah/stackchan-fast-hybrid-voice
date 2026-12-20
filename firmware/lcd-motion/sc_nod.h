#ifndef SC_NOD_H
#define SC_NOD_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { SC_NOD_NONE, SC_NOD_OUT, SC_NOD_RETURN, SC_NOD_RELEASE, SC_NOD_STOP } sc_nod_cmd;
typedef struct {int yaw,pitch;sc_nod_cmd cmd;} sc_nod_action;
typedef struct {uint32_t last,time;int yaw,pitch,target;unsigned phase;bool seen;} sc_nod;
bool sc_nod_begin(sc_nod*,uint32_t,bool,int,int,int,int,int,int);
sc_nod_action sc_nod_step(sc_nod*,uint32_t,bool);
#ifdef __cplusplus
}
#endif
#endif
