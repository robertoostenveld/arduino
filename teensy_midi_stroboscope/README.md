# Teensy LC MIDI controlled stroboscope

This is a Teensy LC firmware for controlling an array of stroboscopes/lights. It provides a MIDI-controllable MOSFET driver with adjustable frequency, brightness, duty cycle, and waveform shape, suitable for up to ten strobe lights.

## Basic functionality

- Teensy LC that acts as USB MIDI device
- The frequency, brightness, duty cycle, and waveform shape of each light are controlled by MIDI CC
- Notes can be used to gate each light, or to initialize the lights to a specific setting
- One phase-based oscillator (0-360°) per output light
- 10 independent PWM outputs on pins: `3, 4, 6, 9, 10, 16, 17, 20, 22, 23` connected to 10 MOSFETs

### MIDI CC mapping

Each PWM pin has 8 CC parameters (1, 2, 3, 4, 5, 6, 7, 8) that are added to the base CC.
The base CC is 10 for pin 3, 20 for pin 4, etc. (stride 10 per light).

| Pin |  CCs    |
|-----|---------|
| all |   1-8   |
| 3   |  11-18  |
| 4   |  21-28  |
| 6   |  31-38  |
| 9   |  41-48  |
| 10  |  51-58  |
| 16  |  61-68  |
| 17  |  71-78  |
| 20  |  81-88  |
| 22  |  91-98  |
| 23  | 101-108 |

| Offset | Function           | Range / behavior                                                    |
|--------|--------------------|---------------------------------------------------------------------|
| base+1 | Frequency          | 0 = frozen phase; 1-127 logarithmically maps to ~0.1-50 Hz          |
| base+2 | Phase offset       | 0-127 linearly maps to -180°..+180° (64 ≈ 0°, default)              |
| base+3 | Lower intensity    | 0-127 maps to 0-255 PWM floor (prevents full black when > 0)        |
| base+4 | Upper intensity    | 0-127 maps to 0-255 PWM ceiling                                     |
| base+5 | Duty cycle         | 0-127 (default 64 ≈ 50%); 0 = fully off, 127 = fully on             |
| base+6 | Rising edge slope  | 0-127; 127 = instant rise, 64 = linear                              |
| base+7 | Falling edge slope | 0-127; 127 = instant fall, 64 = linear                              |
| base+8 | Phase coherence    | 0 = keep own phase; 127 = fully use the average phase of all lights |

CC 1-8 apply the corresponding parameter (base+1..base+8) to all lights at once.

With 50% duty and steepness 64/64 the shape is linear (triangle-like); steepness 127 gives square edges; unequal rise/fall gives saw-like shapes.

The phase coherence parameter blends each light's phase toward the circular mean of all lights' phases: `phase = (1 - weight) * ownPhase + weight * meanPhase`, where `weight = coherence / 127`. At 0 the phase is left unchanged; at 127 it equals the average of all lights.

The output level is interpolated between the lower and upper intensity. Their MIDI values are mapped to PWM with `pwm = 255 * (value / 127)^1.8`; this logarithmic curve compensates for the approximately power-law perception of brightness, so equal steps in MIDI value produce approximately equal steps in perceived brightness.

### MIDI note mapping

Each light has 4 note functions with the same base/stride as CCs . Notes 1-4 apply to all lights, notes 11-14 are for pin 3, etc.

| Offset | Function    | "Note On" behavior                                                                  | "Note Off" behavior        |
|--------|-------------|-------------------------------------------------------------------------------------|----------------------------|
| base+1 | Gate        | Gate on (output enabled)                                                            | Gate off (output disabled) |
| base+2 | Light on    | Gate on, freeze (`frequency=0`), set `phaseDeg=90°`, upper intensity max            | none                       |
| base+3 | Light off   | Gate on, freeze (`frequency=0`), set `phaseDeg=90°`, upper intensity off            | none                       |
| base+4 | Phase reset | Gate on, set `phaseDeg=0°`, reset phase offset to 64 (0°); frequency unchanged      | none                       |

### MIDI to frequency mapping

MIDI value `0` = 0 Hz (frozen), MIDI value `127` = 50 Hz.

MIDI values `1-127` are logarithmically spaced: `hz = 0.1 * 500^((cc-1)/126)` (clamped 0.1-50 Hz).

| MIDI |     Hz | MIDI |     Hz | MIDI |      Hz | MIDI |      Hz |
| ---: | -----: | ---: | -----: | ---: | ------: | ---: | ------: |
|    0 | 0.0000 |   32 | 0.4614 |   64 |  2.2361 |   96 | 10.8377 |
|    1 | 0.1000 |   33 | 0.4847 |   65 |  2.3491 |   97 | 11.3857 |
|    2 | 0.1051 |   34 | 0.5092 |   66 |  2.4679 |   98 | 11.9613 |
|    3 | 0.1104 |   35 | 0.5349 |   67 |  2.5927 |   99 | 12.5661 |
|    4 | 0.1159 |   36 | 0.5620 |   68 |  2.7237 |  100 | 13.2014 |
|    5 | 0.1218 |   37 | 0.5904 |   69 |  2.8615 |  101 | 13.8688 |
|    6 | 0.1280 |   38 | 0.6202 |   70 |  3.0061 |  102 | 14.5700 |
|    7 | 0.1344 |   39 | 0.6516 |   71 |  3.1581 |  103 | 15.3067 |
|    8 | 0.1412 |   40 | 0.6845 |   72 |  3.3178 |  104 | 16.0805 |
|    9 | 0.1484 |   41 | 0.7191 |   73 |  3.4855 |  105 | 16.8936 |
|   10 | 0.1559 |   42 | 0.7555 |   74 |  3.6618 |  106 | 17.7477 |
|   11 | 0.1638 |   43 | 0.7937 |   75 |  3.8469 |  107 | 18.6450 |
|   12 | 0.1720 |   44 | 0.8338 |   76 |  4.0414 |  108 | 19.5877 |
|   13 | 0.1807 |   45 | 0.8760 |   77 |  4.2457 |  109 | 20.5780 |
|   14 | 0.1899 |   46 | 0.9203 |   78 |  4.4604 |  110 | 21.6184 |
|   15 | 0.1995 |   47 | 0.9668 |   79 |  4.6859 |  111 | 22.7114 |
|   16 | 0.2096 |   48 | 1.0157 |   80 |  4.9228 |  112 | 23.8596 |
|   17 | 0.2202 |   49 | 1.0670 |   81 |  5.1717 |  113 | 25.0660 |
|   18 | 0.2313 |   50 | 1.1210 |   82 |  5.4332 |  114 | 26.3333 |
|   19 | 0.2430 |   51 | 1.1777 |   83 |  5.7078 |  115 | 27.6647 |
|   20 | 0.2553 |   52 | 1.2372 |   84 |  5.9964 |  116 | 29.0633 |
|   21 | 0.2682 |   53 | 1.2998 |   85 |  6.2996 |  117 | 30.5328 |
|   22 | 0.2817 |   54 | 1.3655 |   86 |  6.6181 |  118 | 32.0765 |
|   23 | 0.2960 |   55 | 1.4345 |   87 |  6.9527 |  119 | 33.6982 |
|   24 | 0.3109 |   56 | 1.5070 |   88 |  7.3042 |  120 | 35.4020 |
|   25 | 0.3267 |   57 | 1.5832 |   89 |  7.6735 |  121 | 37.1918 |
|   26 | 0.3432 |   58 | 1.6633 |   90 |  8.0615 |  122 | 39.0722 |
|   27 | 0.3605 |   59 | 1.7474 |   91 |  8.4691 |  123 | 41.0477 |
|   28 | 0.3787 |   60 | 1.8357 |   92 |  8.8973 |  124 | 43.1230 |
|   29 | 0.3979 |   61 | 1.9285 |   93 |  9.3471 |  125 | 45.3032 |
|   30 | 0.4180 |   62 | 2.0260 |   94 |  9.8197 |  126 | 47.5937 |
|   31 | 0.4391 |   63 | 2.1285 |   95 | 10.3161 |  127 | 50.0000 |

## Example use cases

Upon startup, all lights will blink at approximately 1 Hz and at maximum intensity.

Sending MIDI note 2 will set the frequency to zero, reset the phase, and set the intensity to the maximum. This is a good starting point if you want to use MIDI note on and off to create a stroboscopic effect.

Sending MIDI note 3 will also set the frequency to zero and reset the phase, but sets the intensity to zero. This is a good starting points if you want to use CC to control the light intensity in a continuous fashion.

If you use different frequencies for different lights, the phase of those lights will drift apart and when you make the frequencies the same again, they will remain out of sync. You can use MIDI note 4 to reset the phase back to zero.

## Testing

The following Python code can be used to forward the MIDI commands from a USB control surface such as the Novation LaunchControl Mini to the Teensy.

```python
import mido

print("Inputs: ", mido.get_input_names())
print("Outputs:", mido.get_output_names())

INPUT_NAME = "Launch Control"
OUTPUT_NAME = "Teensy MIDI Port 1"

# map between input and output
# the LaunchControl Mini top-row knobs are 21-28, and the bottom-row knobs are 41-48
CC_MAP = {
    21: 11,
    22: 12,
    23: 13,
    24: 14,
    25: 15,
    26: 16,
    27: 17,
    28: 18,
    41: 1, 
    42: 2, 
    43: 3, 
    44: 4, 
    45: 5, 
    46: 6, 
    47: 7, 
    48: 8, 
}

# the LaunchControl Mini buttons are note 9, 10, 11, 12, 25, 26, 27, 28
NOTE_MAP = {
    9: 1,  
    10: 2, 
    11: 3, 
    12: 4, 
    25: 11,
    26: 12,
    27: 13,
    28: 14,
}
with mido.open_input(INPUT_NAME) as inp, mido.open_output(OUTPUT_NAME) as out:
    print(f"Forwarding {INPUT_NAME} -> {OUTPUT_NAME} (Ctrl+C to stop)")
    for msg in inp:
        received = msg
        if msg.type == "control_change":
            if msg.control in CC_MAP:
                msg = msg.copy(control=CC_MAP[msg.control])
            print(f"Received CC {received.control} (value {received.value}) -> Sent CC {msg.control} (value {msg.value})")
        elif msg.type in ("note_on", "note_off"):
            if msg.note in NOTE_MAP:
                msg = msg.copy(note=NOTE_MAP[msg.note])
            print(f"Received {received.type} note {received.note} (velocity {received.velocity}) -> Sent {msg.type} note {msg.note} (velocity {msg.velocity})")
        out.send(msg)
```

## Flashing the firmware

In the Arduino IDE tools menu you have to select the Teensy LC board, and the USB type should be set to MIDI+Serial. Note that with the USB type set to MIDI, I get some unexplained and incorrect behavior.

## Wiring the hardware

- **Pins 3,4,6,9,10,16,17,20,22,23** -> MOSFET gate inputs (one per light; use gate resistors and pulldowns as needed).
- **Pin 13 (`ledPin`)** -> onboard Teensy LED (status only).
- **MOSFET source** -> GND.
- **MOSFET drain** -> strobe/LED negative.
- **Strobe/LED positive** -> external power supply positive (match LED/strobe voltage/current).
- **Common ground** -> connect Teensy GND to power supply/MOSFET ground.
- **USB** -> host computer for MIDI control.

Notes:

- Use logic-level MOSFETs and appropriate driver/protection for the load (especially for inductive or high-current strobes).
- Do not power strobe loads from the Teensy 3.3V pin.
