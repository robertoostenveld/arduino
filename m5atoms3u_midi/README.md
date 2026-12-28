# M5AtomS3U + 8Angle/8Encoder USB MIDI controller

M5AtomS3U sketch that auto-detects an M5Stack 8Angle or 8Encoder unit on the Grove I2C port (G1/G2) and sends MIDI CC messages over USB.

- Probes I2C address `0x43` (8Angle) and `0x41` (8Encoder) at startup.
- Reads 8 knob/encoder values and the channel-select switch; 8Encoder buttons send MIDI Note On/Off.
- Updates the unit's LEDs to reflect current values.
- The switch on the unit selects MIDI channel 1 or 2.
- The 8Encoder remembers its values separately for each MIDI channel.
- MIDI is only sent while connected. After (re)connecting, the current values of both MIDI channels are sent once.
- Pressing the AtomS3U button:
  - with the 8Encoder, sets all values to 0 on both MIDI channels (blackout).
  - with the 8Angle, resends the current knob positions on the selected MIDI channel.
- Requires USB Mode and the Upload Mode to be set to "USB-OTG (TinyUSB)" for USB MIDI.

The M5AtomS3U LED shows the status: red during setup (blinking if no unit is found), blue while MIDI is not connected, green when connected, and a yellow flash when MIDI is sent.
