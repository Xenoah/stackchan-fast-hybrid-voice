# StackChan LCD motion prototype

C11 RGB565 compositor and an ESP32-S3 display adapter reference. The on-device build keeps drawing in the existing avatar task and leaves the existing voice pipeline intact. The HUD is not part of this build.

Muse artwork, clips, derived pixel data and production firmware are not distributed. The included fixture has three original colored pixels; it is for testing only. To integrate a permitted local asset, supply a private trusted jolly_asset.inc alongside jolly_lcd.c (271 frame offsets for 270 frames; each patch is a row-local RGB565 span). The adapter is a reference for the v1.1.5 avatar task: register the GNU linker wrap for m5avatar::Face::draw, feed mode and PCM level from the existing loop, and invoke the pause/resume hooks around menu transitions. This is not a standalone firmware image.

stack_control and stack_capture implement a separate C11 voice controller prototype with a mock host. They are not wired into the shipped firmware.

Host checks from this directory:

    cc -std=c11 -Wall -Wextra -Werror -DSTACKCHAN_LCD_SYNTHETIC jolly_lcd.c test_lcd.c -o /tmp/stackchan-lcd-test
    /tmp/stackchan-lcd-test
    cc -std=c11 -Wall -Wextra -Werror stack_control.c stack_capture.c test_control.c -o /tmp/stackchan-control-test
    /tmp/stackchan-control-test
