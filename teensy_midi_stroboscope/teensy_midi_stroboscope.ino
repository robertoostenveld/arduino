#include <math.h>

const uint8_t PWM_PINS[] = { 3, 4, 6, 9, 10, 16, 17, 20, 22, 23 };
#define NUM_CHANNELS 10  // number of active channels, 1-10
static_assert(NUM_CHANNELS >= 1 && NUM_CHANNELS <= 10, "NUM_CHANNELS must be 1-10");

const uint8_t MAX_MIDI_MESSAGES_PER_LOOP = 32;
const uint8_t MIDI_BASE = 10;    // the MIDI note and CC numbers for channel 1 start at 11
const uint8_t MIDI_STRIDE = 10;  // the MIDI note and CC numbers for each subsequent channel start 10 higher

// Each PWM pin has 8 MIDI CC parameters:
//   base+1: frequency (0-127), logarithmic 0.1-50 Hz, 0 Hz = frozen phase
//   base+2: phase offset (0-127), linearly -180 to +180 degrees, 64 ~ 0
//   base+3: lower intensity (0-127), prevents full black
//   base+4: upper intensity (0-127)
//   base+5: duty cycle (0-127), default ~50%
//   base+6: rising edge steepness (0-127), 127 = instant, 64 = linear
//   base+7: falling edge steepness (0-127), 127 = instant, 64 = linear
//   base+8: phase coherence (0-127), 0 = keep own phase, 127 = average of all channels
// CC bases by pin: 3->10, 4->20, 6->30, 9->40, 10->50, 16->60, 17->70, 20->80, 22->90, 23->100

const uint8_t CONTROL_FREQUENCY = 1;
const uint8_t CONTROL_PHASEOFFSET = 2;
const uint8_t CONTROL_LOWER = 3;
const uint8_t CONTROL_UPPER = 4;
const uint8_t CONTROL_DUTY = 5;
const uint8_t CONTROL_RISING = 6;
const uint8_t CONTROL_FALLING = 7;
const uint8_t CONTROL_COHERENCE = 8;

// Each PWM pin has 4 MIDI note parameters:
//   base+1: set the gate on/off
//   base+2: initialize, phase in the middle of the duty on
//   base+3: initialize, phase in the middle of the duty off
//   base+4: reset the phase

const uint8_t NOTE_STARTUP = 0;      // only used for initialization at startup
const uint8_t NOTE_GATE = 1;         // gate on/off
const uint8_t NOTE_CHANNEL_ON = 2;   // channel on
const uint8_t NOTE_CHANNEL_OFF = 3;  // channel off
const uint8_t NOTE_PHASE_RESET = 4;  // reset phase

static unsigned int ledPin = 13;  // for feedback to the user
static unsigned long blinkUntil = 0;

struct Channel {
  uint8_t pin;
  uint8_t frequency;
  uint8_t phaseOffset;
  uint8_t lowerIntensity;
  uint8_t upperIntensity;
  uint8_t dutyCycle;
  uint8_t risingEdgeSteepness;
  uint8_t fallingEdgeSteepness;
  uint8_t coherence;
  bool gate;
  float phaseDeg;
  unsigned long lastUs;
};

Channel channels[NUM_CHANNELS];

void applyControl(Channel &ch, int param, byte value);
void applyNoteOn(Channel &ch, int param, byte velocity);
void applyNoteOff(Channel &ch, int param, byte velocity);

void handleControlChange(byte midichannel, byte control, byte value) {
  // CC 1-8 apply to all channels
  if (control >= 1 && control <= 8) {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
      applyControl(channels[i], control, value);
    }
    return;
  }

  // Higher CCs apply to a specific channel
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    int param = (int)control - MIDI_BASE - i * MIDI_STRIDE;
    if (param < 1 || param > 8) continue;
    applyControl(channels[i], param, value);
    return;
  }
}

void applyControl(Channel &ch, int param, byte value) {
  switch (param) {
    case CONTROL_FREQUENCY:
      ch.frequency = value;
      break;
    case CONTROL_PHASEOFFSET:
      ch.phaseOffset = value;
      break;
    case CONTROL_LOWER:
      ch.lowerIntensity = value;
      break;
    case CONTROL_UPPER:
      ch.upperIntensity = value;
      break;
    case CONTROL_DUTY:
      ch.dutyCycle = value;
      break;
    case CONTROL_RISING:
      ch.risingEdgeSteepness = value;
      break;
    case CONTROL_FALLING:
      ch.fallingEdgeSteepness = value;
      break;
    case CONTROL_COHERENCE:
      ch.coherence = value;
      break;
  }
}

void handleNoteOn(byte midichannel, byte note, byte velocity) {
  // Note 1-4 apply to all channels
  if (note >= 1 && note <= 4) {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
      applyNoteOn(channels[i], note, velocity);
    }
    return;
  }

  // Higher notes apply to a specific channel
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    int param = (int)note - MIDI_BASE - i * MIDI_STRIDE;
    if (param < 1 || param > 4) continue;
    applyNoteOn(channels[i], param, velocity);
    return;
  }
}

void applyNoteOn(Channel &ch, int param, byte velocity) {
  switch (param) {
    case NOTE_STARTUP:
      ch.gate = true;
      ch.frequency = 48;              // approximately 1 Hz
      ch.phaseOffset = 64;            // 0 -> ~-180°, 64 -> 0°, 127 -> ~+180°
      ch.lowerIntensity = 0;          // zero intensity
      ch.upperIntensity = 127;        // full intensity
      ch.dutyCycle = 64;              // ~50%
      ch.risingEdgeSteepness = 127;   // maximum steepness
      ch.fallingEdgeSteepness = 127;  // maximum steepness
      ch.coherence = 0;               // keep own phase
      ch.phaseDeg = 0.0f;             // degrees
      break;
    case NOTE_GATE:
      ch.gate = true;
      break;
    case NOTE_CHANNEL_ON:
      ch.gate = true;
      ch.frequency = 0;               // constantly on or off
      ch.phaseOffset = 64;            // 0 -> ~-180°, 64 -> 0°, 127 -> ~+180°
      ch.lowerIntensity = 0;
      ch.upperIntensity = 127;
      ch.dutyCycle = 64;              // ~50%
      ch.risingEdgeSteepness = 127;   // maximum steepness
      ch.fallingEdgeSteepness = 127;  // maximum steepness
      ch.coherence = 0;               // keep own phase
      ch.phaseDeg = 90.0f;            // degrees, in the middle of the ON part of the duty cycle
      break;
    case NOTE_CHANNEL_OFF:
      ch.gate = true;
      ch.frequency = 0;               // constantly on or off
      ch.phaseOffset = 64;            // 0 -> ~-180°, 64 -> 0°, 127 -> ~+180°
      ch.lowerIntensity = 0;
      ch.upperIntensity = 0;
      ch.dutyCycle = 64;              // ~50%
      ch.risingEdgeSteepness = 127;   // maximum steepness
      ch.fallingEdgeSteepness = 127;  // maximum steepness
      ch.coherence = 0;               // keep own phase
      ch.phaseDeg = 90.0f;            // degrees, in the middle of the ON part of the duty cycle
      break;
    case NOTE_PHASE_RESET:
      ch.gate = true;
      ch.phaseDeg = 0.0f;             // degrees
      ch.phaseOffset = 64;            // 0 -> ~-180°, 64 -> 0°, 127 -> ~+180°
      break;
  }
}

void handleNoteOff(byte midichannel, byte note, byte velocity) {
  // Note 1-4 apply to all channels
  if (note >= 1 && note <= 4) {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
      applyNoteOff(channels[i], note, velocity);
    }
    return;
  }

  // Higher notes apply to a specific channel
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    int param = (int)note - MIDI_BASE - i * MIDI_STRIDE;
    if (param < 1 || param > 4) continue;
    applyNoteOff(channels[i], param, velocity);
    return;
  }
}

void applyNoteOff(Channel &ch, int param, byte velocity) {
  switch (param) {
    case NOTE_GATE:
      ch.gate = false;
      break;
  }
}

float frequencyHz(uint8_t value) {
  if (value == 0) return 0.0f;
  float hz = 0.1f * powf(500.0f, (float)(value - 1) / 126.0f);  // 1-127 -> ~0.1-50 Hz
  if (hz < 0.1f) hz = 0.1f;
  if (hz > 50.0f) hz = 50.0f;
  return hz;
}

void updatePhase() {
  // Increment the phase of each channel with the elapsed time, times the frequency.
  unsigned long now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];

    float hz = frequencyHz(ch.frequency);
    unsigned long dtUs = now - ch.lastUs;
    ch.phaseDeg += hz * 360.0f * ((float)dtUs / 1000000.0f);
    ch.lastUs = now;
    if (ch.phaseDeg >= 360.0f) ch.phaseDeg = fmodf(ch.phaseDeg, 360.0f);
  }
}

void applyPhaseCoherence() {
  // Represent every phase as a unit phasor exp(i*phase). The complex sum is a
  // vector whose angle is the circular mean and whose length indicates how
  // coherent the phases are.
  float sumRe = 0.0f;
  float sumIm = 0.0f;
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    float rad = ch.phaseDeg * 0.0174532925f;
    sumRe += cosf(rad);
    sumIm += sinf(rad);
  }
  float meanMag = sqrtf(sumRe * sumRe + sumIm * sumIm);

  // Compute every new phase from the original phaseDeg first, so that no
  // channel sees another channel's updated phase.
  float newPhaseDeg[NUM_CHANNELS];
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    float phase = ch.phaseDeg;
    float weight = ch.coherence / 127.0f;  // 0 = keep own phase, 1 = fully average

    if (weight > 0.0f && meanMag > 0.0f) {
      // Blend this channel's unit phasor toward the unit mean phasor. Linear
      // interpolation of two unit vectors traces the shorter arc between their
      // angles, so the result is invariant to a rotation of all phases.
      float rad = phase * 0.0174532925f;
      float ownRe = cosf(rad);
      float ownIm = sinf(rad);
      float meanRe = sumRe / meanMag;
      float meanIm = sumIm / meanMag;

      float newRe = (1.0f - weight) * ownRe + weight * meanRe;
      float newIm = (1.0f - weight) * ownIm + weight * meanIm;

      phase = atan2f(newIm, newRe) * 57.2957795f;
      if (phase < 0.0f) phase += 360.0f;
    }
    newPhaseDeg[i] = phase;
  }

  // Apply all updates only once the computation is complete.
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    channels[i].phaseDeg = newPhaseDeg[i];
  }
}

float edgeShape(float x, uint8_t steepness) {
  // Compute the shape of the rising and falling edge.
  if (x <= 0.0f) return 0.0f;
  if (x >= 1.0f) return 1.0f;
  if (steepness >= 127) return 1.0f;  // instant edge

  float s = steepness / 127.0f;  // 0..~1
  // s=0 -> soft curve, s~0.5 -> linear (triangle at 50% duty), s->1 -> steep
  float exponent = powf(2.0f, (0.5f - s) * 4.0f);
  return powf(x, exponent);
}

float intensityPwm(uint8_t value) {
  if (value == 0) return 0.0f;

  float intensityGamma = 1.8f;
  float minOutput = 3.0f;
  return minOutput + (255.0f - minOutput) * powf((float)value / 127.0f, intensityGamma);
}

void applyOutput() {
  // Compute the analog output value for each channel from its phase and write
  // it to the corresponding pin. The phase offset is applied only for rendering
  // so it never feeds back into the oscillator or the coherence average.
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    float duty = ch.dutyCycle / 127.0f;  // 0..1
    float level01;

    if (duty <= 0.0f) {
      level01 = 0.0f;
    } else if (duty >= 1.0f) {
      level01 = 1.0f;
    } else {
      // Apply the phase offset and compute the output level between 0 and 1.
      // 0 -> ~-180°, 64 -> 0°, 127 -> ~+180°
      float offsetDeg = ((float)ch.phaseOffset - 64.0f) / 127.0f * 360.0f;
      float p = (ch.phaseDeg + offsetDeg) / 360.0f;  // 0..1
      p = fmodf(p, 1.0f);
      if (p < 0.0f) p += 1.0f;
      if (p < duty) {
        level01 = edgeShape(p / duty, ch.risingEdgeSteepness);  // rise during on-phase
      } else {
        level01 = 1.0f - edgeShape((p - duty) / (1.0f - duty), ch.fallingEdgeSteepness);  // fall during off-phase
      }
    }

    // Map the MIDI intensity values logarithmically to 0-255 for the output range.
    float lower = intensityPwm(ch.lowerIntensity);
    float upper = intensityPwm(ch.upperIntensity);
    float out = lower + (upper - lower) * level01;
    if (out < 0.0f) out = 0.0f;
    if (out > 255.0f) out = 255.0f;
    analogWrite(ch.pin, ch.gate ? (int)(out + 0.5f) : 0);
  }
}

void blinkOnce(long duration) {
  digitalWrite(ledPin, HIGH);
  blinkUntil = micros() + (unsigned long)duration * 1000;  // stay on for duration (ms -> us)
}

void blinkUpdate() {
  if (blinkUntil != 0 && (long)(micros() - blinkUntil) >= 0) {
    digitalWrite(ledPin, LOW);
    blinkUntil = 0;
  }
}

void setup() {
  pinMode(ledPin, OUTPUT);
  for (int i = 0; i < 10; i++) {  // blink at 10 Hz for 1 second
    digitalWrite(ledPin, HIGH);
    delay(50);
    digitalWrite(ledPin, LOW);
    delay(50);
  }

  unsigned long now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    pinMode(PWM_PINS[i], OUTPUT);
    analogWriteFrequency(PWM_PINS[i], 46875);
    Channel &ch = channels[i];
    ch.pin = PWM_PINS[i];
    ch.lastUs = now;
    applyNoteOn(ch, NOTE_STARTUP, 0);
  }
  analogWriteResolution(8);

  usbMIDI.setHandleNoteOff(handleNoteOff);
  usbMIDI.setHandleNoteOn(handleNoteOn);
  usbMIDI.setHandleControlChange(handleControlChange);
}

void loop() {
  // Blink shortly whenever a MIDI message is received.
  bool midiReceived = false;
  for (uint8_t n = 0; n < MAX_MIDI_MESSAGES_PER_LOOP && usbMIDI.read(); n++) {
    midiReceived = true;
  }
  if (midiReceived) {
    blinkOnce(10);
  }
  blinkUpdate();

  // Update the phase for each channel and set the output to the corresponding value.
  updatePhase();
  applyPhaseCoherence();
  applyOutput();
}
