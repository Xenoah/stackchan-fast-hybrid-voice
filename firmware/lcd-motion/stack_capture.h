#ifndef STACK_CAPTURE_H
#define STACK_CAPTURE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "stack_control.h"
#define SC_FRAME_SAMPLES 1600U
#define SC_CLIP_FRAMES 40U
typedef struct {
 /* App supplies this object (128KB) via static storage or PSRAM. */
 uint8_t pcm[SC_PCM_BYTES];
 size_t used;
 unsigned active, quiet;
 bool started, complete;
} sc_capture;
void sc_capture_reset(sc_capture *);
bool sc_capture_voiced(const int16_t frame[SC_FRAME_SAMPLES]);
/* Push one hardware frame; true exactly once when clip ready. Reset after handing clip off. */
bool sc_capture_frame(sc_capture *,const int16_t frame[SC_FRAME_SAMPLES]);
#endif
