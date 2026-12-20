#pragma once
#include <cstdint>
/* Called by the existing loop; all LCD traffic stays on Avatar::drawLoop. */
void jolly_bridge_init();
void jolly_mode(bool enabled, uint8_t mode, uint8_t pcm);
void jolly_pause_begin();
void jolly_pause_end();
void jolly_resume();
void jolly_bubble(const char* text);
