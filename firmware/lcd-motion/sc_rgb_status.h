#ifndef SC_RGB_STATUS_H
#define SC_RGB_STATUS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { SC_LED_STANDBY, SC_LED_LISTENING, SC_LED_THINKING,
 SC_LED_SPEAKING, SC_LED_MUTED, SC_LED_WAIT_PC, SC_LED_COUNT } sc_led_state;
typedef struct {uint8_t r,g,b;} sc_rgb;
sc_rgb sc_led_color(sc_led_state state);
#ifdef __cplusplus
}
#endif
#endif
