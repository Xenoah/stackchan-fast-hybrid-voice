#ifndef JOLLY_LCD_API_H
#define JOLLY_LCD_API_H
#include <stdint.h>
#include <stdbool.h>
enum { JOLLY_LCD_W=320, JOLLY_LCD_H=240, JOLLY_X=48, JOLLY_Y=8, JOLLY_S=224 };
typedef enum { JL_IDLE, JL_LISTEN, JL_SPEAK } jl_mode;
typedef struct { uint32_t mode_since, last_ms; uint16_t frame, mouth_q8; jl_mode mode; bool started, force; } jl;
typedef void (*jl_push)(void *, int x, int y, int n, const uint16_t *row);
/* Synchronous push must copy/consume the row before returning; enqueue DMA with owned buffers. */
void jl_init(jl *); void jl_force_redraw(jl *);
bool jl_step(jl *, uint32_t ms, jl_mode mode, uint8_t pcm_level, jl_push, void *);
unsigned jl_asset_size(void);
#endif
