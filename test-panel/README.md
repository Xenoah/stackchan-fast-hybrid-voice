# Stack-chan USB test control
Install pyserial in the Python environment used to run this panel.
Run `python stackchan_test_panel.py --serial-port COM4` with the correct USB port and open http://127.0.0.1:18767/ on the same PC.
Run `python -B test_panel.py` to verify the HTTP behavior with a mock, without touching the device.
The matching CoreS3 firmware patch is in firmware/lcd-motion/usb-voice-test.patch; the firmware must be built with native USB CDC enabled.
Opening the panel does not start the microphone. While testing, a physical tap or the Stop button stops the USB-initiated session. There is also a 25-second expiry. The status covers USB test mode only, not ordinary wake-word listening; Stop does not mute an unrelated, existing wake-word or conversation session.
