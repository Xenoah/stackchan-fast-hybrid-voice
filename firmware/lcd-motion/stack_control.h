#ifndef STACK_CONTROL_H
#define STACK_CONTROL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define SC_TEXT_CAP 384U
#define SC_TOKEN_LEN 16U
#define SC_PCM_BYTES 128000U

/* Event-loop API, never call back synchronously from an I/O callback. */
typedef enum { SC_WAIT_PC, SC_OFF, SC_STANDBY, SC_LISTENING, SC_CHECK_NAME,
 SC_RECOGNIZING, SC_FAST, SC_THINKING, SC_SPEAKING, SC_REARM } sc_phase;
typedef enum { SC_READY, SC_WAKE, SC_HEAR, SC_POLL } sc_job;
typedef enum { SC_INFO_NONE, SC_INFO_LINK, SC_INFO_TIMEOUT, SC_INFO_AUDIO } sc_info;
typedef struct {
 void *ctx;
 /* enable/stop RX only, do not trigger movement. pcm is copied/leased synchronously by net(). */
 bool (*mic)(void *, bool enable);
 bool (*net)(void *, sc_job, uint32_t id, const char *conversation, const char *turn,
             const uint8_t *pcm, size_t bytes);
 void (*cancel_net)(void *, uint32_t id);
 bool (*say)(void *, uint32_t id, const char *utf8);
 void (*stop_say)(void *, uint32_t id);
 void (*status)(void *, sc_phase, sc_info);
 void (*session)(void *, char out[17]); /* 16 random lowercase hex chars plus NUL */
} sc_io;
typedef struct {
 sc_io io;
 sc_phase phase, rearm_phase;
 uint32_t serial, deadline, next, last_turn, turn_started, active_net, active_audio;
 sc_job request;
 bool connected, ready, muted, start_pending, conversation, mic_on, turn_active;
 char session_id[17], turn_id[17];
} sc;
bool sc_init(sc *, const sc_io *, uint32_t now);
void sc_link(sc *, bool connected, uint32_t now);
void sc_tick(sc *, uint32_t now);
void sc_head_tap(sc *, uint32_t now);
void sc_screen_tap(sc *, uint32_t now);
bool sc_clip(sc *, const uint8_t *, size_t, uint32_t now);
void sc_http(sc *, uint32_t id, int status, const void *body, size_t bytes, uint32_t now);
void sc_audio_done(sc *, uint32_t id, bool played, uint32_t now);
#endif
