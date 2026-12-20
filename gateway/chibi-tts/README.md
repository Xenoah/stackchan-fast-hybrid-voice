# Optional local chibi-tts

The device can keep the existing VOICEVOX-facing API. Install Node.js 22 or later, then run npm ci --ignore-scripts in this folder and start node chibi-stackchan.mjs. The official chibi-runtime package loads and integrity-checks its model files on first startup. The service binds solely to 127.0.0.1:50024. This package includes no weights or recorded speech.

Launch the existing gateway with --chibi-tts in addition to its required LAN arguments. Speaker 3 then uses the built-in chibi voice mio; a synthesis failure automatically falls back to the existing VOICEVOX service on 127.0.0.1:50021. Other speaker selections and default gateway behavior are unchanged. No spoken text is logged by the adapter.

Upstream: https://github.com/simulacra-inc/chibi-runtime and https://github.com/simulacra-inc/chibi-tts .
