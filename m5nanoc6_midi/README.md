# M5NanoC6 + 8Angle/8Encoder MIDI Controller

M5NanoC6 sketch that auto-detects an M5Stack 8Angle or 8Encoder unit on I2C (G1/G2) and sends MIDI CC messages over Bluetooth.

- Probes I2C address `0x43` (8Angle) and `0x41` (8Encoder) at startup.
- Reads 8 knob/encoder values and the channel-select switch; 8Encoder buttons send MIDI Note On/Off.
- Updates the unit's LEDs to reflect current values.
