# StackChan LCD motion prototype

> **Hardware hold:** The combined close-up and board RGB candidate passed PC tests and the CoreS3 build, but repeatedly rebooted with PANIC on the physical CoreS3 while starting the voice UI. The prior full-color firmware (without the new camera/RGB integration) was restored. Do not deploy this combined candidate until the failing path is isolated.

C11 RGB565 compositor and an ESP32-S3 display adapter reference. The on-device build keeps drawing in the existing avatar task and leaves the existing voice pipeline intact. The HUD is not part of this build.

Muse artwork, clips, derived pixel data and production firmware are not distributed. The included fixture has only original test color spans; it is for testing only. To integrate a permitted local asset, supply a private trusted jolly_asset.inc alongside jolly_lcd.c (271 frame offsets for 270 frames; each patch is a row-local RGB565 span). The adapter is a reference for the v1.1.5 avatar task: register the GNU linker wrap for m5avatar::Face::draw, feed mode and PCM level from the existing loop, and invoke the pause/resume hooks around menu transitions. This is not a standalone firmware image.

stack_control and stack_capture implement a separate C11 voice controller prototype with a mock host. They are not wired into the shipped firmware.

Host checks from this directory:

    cc -std=c11 -Wall -Wextra -Werror -DSTACKCHAN_LCD_SYNTHETIC jolly_lcd.c test_lcd.c -o /tmp/stackchan-lcd-test
    /tmp/stackchan-lcd-test
    cc -std=c11 -Wall -Wextra -Werror stack_control.c stack_capture.c test_control.c -o /tmp/stackchan-control-test
    /tmp/stackchan-control-test

## Physical board RGB status

The avatar display does not draw a status lamp. The board RGB LED shows low blue standby, cyan listening, amber thinking, green speaking, low red muted, and dim purple while waiting for the PC. TTS errors use brighter red for 3 seconds. The voice UI suspends the gaming RGB animation; other modes retain the existing LED handling.

The C color table is in sc_rgb_status.c. The companion cores3-voice-rgb.patch integrates this module into the first Jolly-enabled v1.1.5 candidate (not stock upstream). Copy sc_rgb_status.c and sc_rgb_status.h into the firmware src directory. The separate renderer and adapter files in this directory replace the originals. Host testing checks the color table, not the physical RGB output.

    cc -std=c11 -Wall -Wextra -Werror sc_rgb_status.c test_rgb_status.c -o /tmp/stackchan-rgb-test
    /tmp/stackchan-rgb-test


## Full-color speech close-up

The renderer keeps the original full-color RGB565 source, not pixel art. The CoreS3 adapter eases the camera to a face close-up during speech and back afterward, using six bounded redraw steps per transition. Once framing settles, it sends only changed mouth spans; mouth aperture tracks the measured TTS playback level. Other modes keep the existing framing. The visual source and real firmware image remain local.

The Windows host tests exercise idle and listening redraws, a forced redraw on reframing, and closed, soft and strong synthetic mouth levels. ESP32-S3 build results do not measure the physical screen, LED, or audio timing.
