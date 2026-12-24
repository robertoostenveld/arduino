# M5NanoC6 + 8Encoder MIDI Controller

M5NanoC6 (or M5Dial) sketch that reads an M5Stack 8Encoder unit and sends MIDI CC messages over Bluetooth.

- Reads 8 rotary encoder positions and button states over I2C.
- Sends MIDI control change messages (channel selectable via switch).
- Sets encoder LEDs to indicate current values.

NOTE: This sketch is superseded by m5nanoc6_midi, which works both for the 8Encoder and the 8Angle.
