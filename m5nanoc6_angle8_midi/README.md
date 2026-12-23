# M5NanoC6 + 8Angle MIDI Controller

M5NanoC6 (or M5Dial) sketch that reads an M5Stack 8Angle input module and sends MIDI CC messages over Bluetooth.

- Reads 8 analog knob values over I2C from the 8Angle unit.
- Maps knob positions to MIDI control changes on selectable channels.
- Updates 8Angle LEDs to reflect current values.
