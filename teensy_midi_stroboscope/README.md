# Teensy LC MIDI controlled stroboscope

This is a Teensy LC firmware for controlling a stroboscope/light. It provides a MIDI-controllable LED/strobe driver with adjustable brightness, frequency, duty cycle, and waveform shape, suitable for up to ten MOSFET-switched strobe lights.

## Functionality

- USB MIDI device via Teensy `usbMIDI` (set Teensy USB Type to include MIDI).
- 10 independent PWM outputs on Teensy LC pins: `3, 4, 6, 9, 10, 16, 17, 20, 22, 23`.
- Per-channel phase-based oscillator (0-360°, microsecond timing): frequency/duty/shape changes do not reset phase, so updates are smooth (no discontinuity). At 0 Hz the phase freezes and output stays at its current phase position.
- Built-in LED (pin 13) blinks 10 Hz for 1 s at startup, and blinks briefly on each received MIDI message.

### MIDI mapping

Each PWM pin has 7 CC parameters (1, 2, 3, 4, 5, 6, 7) that are added to the base CC. 
The base CC is 10 for pin 3, 20 for pin 4, etc.

| Pin |  CCs    |
|-----|---------|
| all |   1-7   |
| 3   |  11-17  |
| 4   |  21-27  |
| 6   |  31-37  |
| 9   |  41-47  |
| 10  |  51-57  |
| 16  |  61-67  |
| 17  |  71-77  |
| 20  |  81-87  |
| 22  |  91-97  |
| 23  | 101-107 |

| Offset | Function           | Range / behavior                                             |
|--------|--------------------|--------------------------------------------------------------|
| base+1 | Frequency          | 0 = frozen phase; 1-127 logarithmically maps to ~0.1-50 Hz   |
| base+2 | Phase offset       | 0-127 linearly maps to -180°..+180° (64 ≈ 0°, default)        |
| base+3 | Lower intensity    | 0-127 maps to 0-255 PWM floor (prevents full black when > 0) |
| base+4 | Upper intensity    | 0-127 maps to 0-255 PWM ceiling                              |
| base+5 | Duty cycle         | 0-127 (default 64 ≈ 50%); 0 = fully off, 127 = fully on      |
| base+6 | Rising edge slope  | 0-127; 127 = instant rise, 64 = linear                       |
| base+7 | Falling edge slope | 0-127; 127 = instant fall, 64 = linear                       |

CC 1-7 apply the corresponding parameter (base+1..base+7) to all lights at once.

| MIDI message | Function                                          |
|--------------|---------------------------------------------------|
| Note On 1    | Gate on all lights                                |
| Note Off 1   | Gate off all lights (forces all outputs to 0)     |
| Note On/Off  | Gate that light (note 11 = pin 3, 21 = pin 4, …)  |

Each light has its own gate with a stride of 10: note 11 controls pin 3, note 21 controls pin 4, note 31 controls pin 6, … note 101 controls pin 23 (note = 1 + 10 × light number). Note 1 gates all lights together.

The output level is interpolated between lower and upper intensity by the waveform. With 50% duty and steepness 64/64 the shape is linear (triangle-like); steepness 127 gives square edges; unequal rise/fall gives saw-like shapes.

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

## Hardware connection

Target: Teensy LC.

- **Pins 3,4,6,9,10,16,17,20,22,23** -> MOSFET gate inputs (one per channel; use gate resistors and pulldowns as needed).
- **Pin 13 (`ledPin`)** -> onboard Teensy LED (status only).
- **MOSFET source** -> GND.
- **MOSFET drain** -> strobe/LED negative.
- **Strobe/LED positive** -> external power supply positive (match LED/strobe voltage/current).
- **Common ground** -> connect Teensy GND to power supply/MOSFET ground.
- **USB** -> host computer for MIDI control.

Notes:
- Use logic-level MOSFETs and appropriate driver/protection for the load (especially for inductive or high-current strobes).
- Do not power strobe loads from the Teensy 3.3V pin.
