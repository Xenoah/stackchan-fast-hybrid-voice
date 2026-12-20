#include "sc_rgb_status.h"
sc_rgb sc_led_color(sc_led_state state) {
 static const sc_rgb colors[SC_LED_COUNT]={{0,6,28},{0,40,48},{58,34,0},
      {0,55,10},{24,0,0},{14,11,29}};
 return (unsigned)state<SC_LED_COUNT ? colors[state] : (sc_rgb){0,0,0};
}
