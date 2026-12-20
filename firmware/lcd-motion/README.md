# StackChan LCD motion prototype

> **Do not deploy the earlier unguarded build.** It repeatedly rebooted with PANIC while starting the voice UI and was rolled back. The guarded revision below reached standby and completed an initial automated TTS cycle on one CoreS3; an extended run is separate. The exact PANIC site has not been captured.

C11 RGB565 compositor and an ESP32-S3 display adapter reference. The on-device build keeps drawing in the existing avatar task and leaves the existing voice pipeline intact. The HUD is not part of this build.

Muse artwork, clips, derived pixel data and production firmware are not distributed. The included fixture has only original test color spans; it is for testing only. To integrate a permitted local asset, supply a private trusted jolly_asset.inc alongside jolly_lcd.c (271 frame offsets for 270 frames; each patch is a row-local RGB565 span). The adapter is a reference for the v1.1.5 avatar task: register the GNU linker wrap for m5avatar::Face::draw, feed mode and PCM level from the existing loop, and invoke the pause/resume hooks around menu transitions. This is not a standalone firmware image.

stack_control and stack_capture implement a separate C11 voice controller prototype with a mock host. They are not wired into the shipped firmware.

Host checks from this directory:

    cc -std=c11 -Wall -Wextra -Werror -DSTACKCHAN_LCD_SYNTHETIC jolly_lcd.c test_lcd.c -o /tmp/stackchan-lcd-test
    /tmp/stackchan-lcd-test
    cc -std=c11 -Wall -Wextra -Werror stack_control.c stack_capture.c test_control.c -o /tmp/stackchan-control-test
    /tmp/stackchan-control-test

## Physical board RGB status

The avatar display does not draw a status lamp. The board RGB LED shows low blue standby, yellow during conversation capture and speech recognition, amber thinking, green speaking, low red muted, and dim purple while waiting for the PC. TTS errors use brighter red for 3 seconds. The voice UI suspends the gaming RGB animation; other modes retain the existing LED handling.

The C color table is in sc_rgb_status.c. The companion cores3-voice-rgb.patch integrates this module into the first Jolly-enabled v1.1.5 candidate (not stock upstream). Apply listening-yellow.patch after the guarded integration to keep wake-name standby blue. Copy sc_rgb_status.c and sc_rgb_status.h into the firmware src directory. The separate renderer and adapter files in this directory replace the originals. Host testing checks the color table, not the physical RGB output.

    cc -std=c11 -Wall -Wextra -Werror sc_rgb_status.c test_rgb_status.c -o /tmp/stackchan-rgb-test
    /tmp/stackchan-rgb-test


## Full-color speech close-up

The renderer keeps the original full-color RGB565 source, not pixel art. The CoreS3 adapter eases the camera to a face close-up during speech and back afterward, using six bounded redraw steps per transition. Once framing settles, it sends only changed mouth spans; mouth aperture tracks the measured TTS playback level. Other modes keep the existing framing. The visual source and real firmware image remain local.

The Windows host tests exercise idle and listening redraws, a forced redraw on reframing, and closed, soft and strong synthetic mouth levels. ESP32-S3 build results do not measure the physical screen, LED, or audio timing.

## Guarded CoreS3 startup

Use avatar-draw-stack.patch within the M5Stack-Avatar v0.10.0 dependency checkout as well as the main firmware integration patch. The ESP-IDF display task receives 4096 bytes rather than 2048, and the display scanline uses a single static buffer. The RGB and custom display paths activate only after the voice relay is ready. RGB updates are moved out of the playback-service callback; zoom spans are bounded to the panel. These modifications address possible startup failure paths, not a confirmed individual cause.

## Reply speech bubble

The separate LCD build previews up to two lines of the reply in a bottom speech bubble, leaving the eyes and mouth visible. Japanese wraps on whole UTF-8 characters and long replies end with an ellipsis. It uses the existing display task and existing Japanese Gothic font; the update is streamed through a bounded text snapshot, not a new network endpoint. Reply text is not stored by this feature. The CoreS3 build and host layout tests do not yet establish physical display timing for the bubble.

    cc -std=c11 -Wall -Wextra -Werror sc_bubble.c test_bubble.c -o /tmp/stackchan-bubble-test
    /tmp/stackchan-bubble-test

## Charm-inspired conversation motion

Apply charm-adaptive-motions.patch on top of the guarded build with listening-yellow.patch. This standalone motion branch is separate from the reply bubble. Capture and recognition use a small attention move. Waiting for a reply uses a short asymmetric look, then settles, including during repeated polling. Speech keeps the PCM-driven mouth and close-up, followed by easing back to idle. This does not indicate external tool use, alter the voice relay, change the board LED, or move servos. The same display task handles the extra frames.

The interaction reference was the [Meta product guide](https://www.meta.com/help/muse-charm/1181480467640620/), [Meta product announcement](https://about.fb.com/news/2026/12/meet-muse-charm-the-on-the-go-device-made-just-for-your-muse/), and [Impress Watch hands-on](https://www.watch.impress.co.jp/docs/review/review/2162522.html). No third-party media or character assets are included in this patch.

## Wake earcon

On the guarded motion build, apply wake-earcon.patch and copy sc_wake_earcon.h into src. The original 42 ms tone plays once before each new name- or tap-started conversation, not on rearm or standby. It does not override another sound or change master volume. The capture starts after speaker drain and at least 24 ms of settling; a stalled cue is stopped after a bounded wait. Existing response playback and lip-sync stay unchanged.

## Nod planner (simulation only)

sc_nod.c is a portable, actuator-free planner for a short 2.5-degree pitch gesture after a completed reply. It requires a certified baseline, preserves yaw, checks limits with margin, rate-limits and supports cancellation. The real servo adapter and binaries are deliberately not included or deployed: this source does not switch a servo on or verify commissioning, torque release, or a particular unit's mechanical clearance.

    cc -std=c11 -Wall -Wextra -Werror sc_nod.c test_nod.c -o /tmp/stackchan-nod-test
    /tmp/stackchan-nod-test

## Keep the close-up across reply phases

Apply filler-zoom-hold.patch on top of guarded Charm motion and wake earcon. When filler playback succeeds, the camera holds its close-up during the asynchronous answer wait, using a closed-mouth frame. It remains close for the spoken answer and releases on final playback completion, cancellation, link error or timeout. No change to TTS, the microphone LED or the servo is required.

## Shorter speech endpoint

Apply short-capture-endpoint.patch after filler-zoom-hold.patch. The 100 ms frame cadence is unchanged. Conversation blanks now end a voiced capture after four frames (400 ms), or five after only two or three voiced frames; the wake-name threshold stays at six frames. One-frame noise and the maximum capture limit behave as before.
