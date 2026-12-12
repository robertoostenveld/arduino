# Teensy LC MIDI controlled stroboscrope 

This is a Teensy LC firmware for controlling a stroboscope/light. It provides a MIDI-controllable LED/strobe driver with adjustable brightness, frequency, duty cycle, and waveform shape, suitable for a MOSFET-switched strobe light.

## Functionality

- USB MIDI device via Teensy `usbMIDI` (set Teensy USB Type to include MIDI).
- PWM output on `strobePin` (pin 16).
- Phase-based oscillator (0–360°, microsecond timing): frequency/duty/shape changes do not reset phase, so updates are smooth (no discontinuity). At 0 Hz the phase freezes and output stays at its current phase position.
- Built-in LED (pin 13) blinks 10 Hz for 1 s at startup, and blinks briefly on each received MIDI message.

### MIDI mapping

| MIDI message | Function | Range / behavior |
|---|---|---|
| CC 40 | Lower intensity | 0–127 maps to 0–255 PWM floor (prevents full black when > 0) |
| CC 41 | Upper intensity | 0–127 maps to 0–255 PWM ceiling |
| CC 42 | Frequency | 0 = frozen phase; 1–127 logarithmically maps to ~0.1–50 Hz |
| CC 43 | Duty cycle | 0–127 (default 64 ≈ 50%); 0 = fully off, 127 = fully on |
| CC 44 | Rising edge steepness | 0–127; 127 = instant rise, 64 = linear |
| CC 45 | Falling edge steepness | 0–127; 127 = instant fall, 64 = linear |
| Note On | Gate on | Enables output (`level` from waveform) |
| Note Off | Gate off | Forces output to 0 |

The output level is interpolated between lower and upper intensity by the waveform. With 50% duty and steepness 64/64 the shape is linear (triangle-like); steepness 127 gives square edges; unequal rise/fall gives saw-like shapes.

## Connection

Target: Teensy LC (pins 3, 4, 6, 9, 10, 16, 17, 20, 22, 23 are PWM-capable).

- **Pin 16 (`strobePin`)** -> MOSFET gate (use an appropriate gate resistor; add pulldown if needed). MOSFET switches the strobe/LED load.
- **Pin 13 (`ledPin`)** -> onboard Teensy LED (status only).
- **MOSFET source** -> GND.
- **MOSFET drain** -> strobe/LED negative.
- **Strobe/LED positive** -> external power supply positive (match LED/strobe voltage/current).
- **Common ground** -> connect Teensy GND to power supply/MOSFET ground.
- **USB** -> host computer for MIDI control.

Notes:
- Use a logic-level MOSFET and a flyback/appropriate driver as required by the load (especially for inductive or high-current strobes).
- Do not power the strobe load from the Teensy 3.3V pin.

## Testing

The following Python code can be used to forward the MIDI commands from a Novation LaunchControl mini to the Teensy.

```python
import mido

print("Inputs: ", mido.get_input_names())
print("Outputs:", mido.get_output_names())

INPUT_NAME = "Launch Control"
OUTPUT_NAME = "Teensy MIDI Port 1"

with mido.open_input(INPUT_NAME) as inp, mido.open_output(OUTPUT_NAME) as out:
    print(f"Forwarding {INPUT_NAME} -> {OUTPUT_NAME} (Ctrl+C to stop)")
    for msg in inp:
        print(msg)          # optional: shows what the controller sends
        out.send(msg)
```

