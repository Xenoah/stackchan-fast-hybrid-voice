#pragma once
// Set the relay’s RFC1918 LAN IPv4 and same local VOICEVOX relay port.
// The device refuses to record or transmit to an unconfigured relay.
#define STACKCHAN_RELAY_HOST ""
#define STACKCHAN_RELAY_PORT 50022
// Set to 1 only if you deliberately want to enable the microphone after boot.
#define STACKCHAN_AUTO_TALK 0
