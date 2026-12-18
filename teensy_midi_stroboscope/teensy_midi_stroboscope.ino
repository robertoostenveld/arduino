#include <math.h>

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

#define NUM_CHANNELS 2  // number of active channels, 1-10
static_assert(NUM_CHANNELS >= 1 && NUM_CHANNELS <= 10, "NUM_CHANNELS must be 1-10");

const uint8_t PWM_PINS[] = { 3, 4, 6, 9, 10, 16, 17, 20, 22, 23 };
const uint8_t CC_BASE_OFFSET = 10;  // the first group of MIDI CC numbers goes from 11-16
const uint8_t CC_STRIDE = 10;       // the second group of MIDI numbers starts 10 higher

const uint8_t NOTE_ALL = 1;      // note 1 gates all lights together
const uint8_t NOTE_BASE = 11;    // note 11 -> channel 0 (pin 3), 21 -> channel 1, etc.
const uint8_t NOTE_STRIDE = 10;  // notes are spaced 10 apart

const uint8_t PARAM_FREQUENCY = 1;
const uint8_t PARAM_PHASEOFFSET = 2;
const uint8_t PARAM_LOWER = 3;
const uint8_t PARAM_UPPER = 4;
const uint8_t PARAM_DUTY = 5;
const uint8_t PARAM_RISING = 6;
const uint8_t PARAM_FALLING = 7;
const uint8_t PARAM_COHERENCE = 8;

const uint8_t MAX_MIDI_MESSAGES_PER_LOOP = 32;

int ledPin = 13;  // for feedback to the user

struct Channel {
  float frequencyHz;
  float phaseOffsetDeg;
  uint8_t lowerIntensity;
  uint8_t upperIntensity;
  float duty;
  float risingExponent;
  float fallingExponent;
  float coherenceWeight;
  uint8_t pin;
  bool gate;
  float phaseDeg;
  float outPhaseDeg;
  int lastPwm;
  unsigned long lastUs;
};

Channel channels[NUM_CHANNELS];

static unsigned long blinkUntil = 0;
static bool coherenceActive = false;

void updateCoherenceActive() {
  coherenceActive = false;
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    if (channels[i].coherenceWeight > 0.0f) {
      coherenceActive = true;
      return;
    }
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

float frequencyHz(uint8_t value) {
  if (value == 0) return 0.0f;
  float hz = 0.1f * powf(500.0f, (float)(value - 1) / 126.0f);
  if (hz < 0.1f) hz = 0.1f;
  if (hz > 50.0f) hz = 50.0f;
  return hz;
}

float phaseOffsetDeg(uint8_t value) {
  // linear mapping: 0 -> -180 deg, 127 -> +180 deg (64 ~ 0 deg)
  return -180.0f + ((float)value / 127.0f) * 360.0f;
}

float edgeExponent(uint8_t steepness) {
  if (steepness >= 127) return 0.0f;
  float s = steepness / 127.0f;
  return powf(2.0f, (0.5f - s) * 4.0f);
}

float edgeShape(float x, float exponent) {
  if (x <= 0.0f) return 0.0f;
  if (x >= 1.0f || exponent <= 0.0f) return 1.0f;
  return powf(x, exponent);
}

void applyOutput(Channel &ch) {
  float level01;

  if (ch.duty <= 0.0f) {
    level01 = 0.0f;
  } else if (ch.duty >= 1.0f) {
    level01 = 1.0f;
  } else {
    float p = ch.outPhaseDeg / 360.0f;  // 0..1
    if (p < ch.duty) {
      level01 = edgeShape(p / ch.duty, ch.risingExponent);  // rise during on-phase
    } else {
      level01 = 1.0f - edgeShape((p - ch.duty) / (1.0f - ch.duty), ch.fallingExponent);  // fall during off-phase
    }
  }

  float out = ch.lowerIntensity + (ch.upperIntensity - ch.lowerIntensity) * level01;
  if (out < 0.0f) out = 0.0f;
  if (out > 255.0f) out = 255.0f;
  int pwm = ch.gate ? (int)(out + 0.5f) : 0;
  if (pwm != ch.lastPwm) {
    analogWrite(ch.pin, pwm);
    ch.lastPwm = pwm;
  }
}

// Add the phase offset to the (coherence-updated) oscillator phase and render.
// The offset is applied here, after phaseDeg has been advanced and coherence blended,
// so it never feeds back into the oscillator or the coherence average.
void refreshOutput(Channel &ch) {
  ch.outPhaseDeg = ch.phaseDeg + ch.phaseOffsetDeg;
  if (ch.outPhaseDeg >= 360.0f) ch.outPhaseDeg -= 360.0f;
  if (ch.outPhaseDeg < 0.0f) ch.outPhaseDeg += 360.0f;
  applyOutput(ch);
}

void setParameter(Channel &ch, int param, byte value) {
  switch (param) {
    case PARAM_FREQUENCY:
      ch.frequencyHz = frequencyHz(value);
      break;
    case PARAM_PHASEOFFSET:
      ch.phaseOffsetDeg = phaseOffsetDeg(value);
      break;
    case PARAM_LOWER:
      ch.lowerIntensity = map(value, 0, 127, 0, 255);
      break;
    case PARAM_UPPER:
      ch.upperIntensity = map(value, 0, 127, 0, 255);
      break;
    case PARAM_DUTY:
      ch.duty = value / 127.0f;
      break;
    case PARAM_RISING:
      ch.risingExponent = edgeExponent(value);
      break;
    case PARAM_FALLING:
      ch.fallingExponent = edgeExponent(value);
      break;
    case PARAM_COHERENCE:
      ch.coherenceWeight = value / 127.0f;
      updateCoherenceActive();
      break;
  }
}

void handleControlChange(byte channel, byte control, byte value) {
  // CC 1-8 apply the corresponding parameter to all lights
  if (control >= 1 && control <= 8) {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
      setParameter(channels[i], control, value);
    }
    return;
  }
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    int base = CC_BASE_OFFSET + i * CC_STRIDE;
    int param = (int)control - base;
    if (param < 1 || param > 8) continue;

    setParameter(channels[i], param, value);
    return;
  }
}

void handleNoteOn(byte channel, byte note, byte velocity) {
  if (note == NOTE_ALL) {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
      channels[i].gate = true;
    }
    return;
  }
  int n = (int)note - NOTE_BASE;
  if (n < 0 || n % NOTE_STRIDE != 0) return;
  int i = n / NOTE_STRIDE;
  if (i >= NUM_CHANNELS) return;
  channels[i].gate = true;
}

void handleNoteOff(byte channel, byte note, byte velocity) {
  if (note == NOTE_ALL) {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
      channels[i].gate = false;
    }
    return;
  }
  int n = (int)note - NOTE_BASE;
  if (n < 0 || n % NOTE_STRIDE != 0) return;
  int i = n / NOTE_STRIDE;
  if (i >= NUM_CHANNELS) return;
  channels[i].gate = false;
}

void setup() {
  pinMode(ledPin, OUTPUT);

  unsigned long now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    ch.pin = PWM_PINS[i];
    setParameter(ch, PARAM_LOWER, 0);
    setParameter(ch, PARAM_UPPER, 127);
    setParameter(ch, PARAM_FREQUENCY, 64);
    setParameter(ch, PARAM_PHASEOFFSET, 64);
    setParameter(ch, PARAM_DUTY, 64);
    setParameter(ch, PARAM_RISING, 127);
    setParameter(ch, PARAM_FALLING, 127);
    setParameter(ch, PARAM_COHERENCE, 0);
    ch.gate = true;
    ch.phaseDeg = 0.0f;
    ch.lastPwm = -1;
    ch.lastUs = now;

    pinMode(ch.pin, OUTPUT);
    analogWriteFrequency(ch.pin, 46875);
  }
  updateCoherenceActive();
  analogWriteResolution(8);

  usbMIDI.setHandleNoteOff(handleNoteOff);
  usbMIDI.setHandleNoteOn(handleNoteOn);
  usbMIDI.setHandleControlChange(handleControlChange);

  for (int i = 0; i < 10; i++) {  // blink at 10 Hz for 1 second
    digitalWrite(ledPin, HIGH);
    delay(50);
    digitalWrite(ledPin, LOW);
    delay(50);
  }

  now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    channels[i].lastUs = now;
    refreshOutput(channels[i]);
  }
}

void applyPhaseCoherence() {
  if (!coherenceActive) return;

  // Represent every phase as a unit phasor exp(i*phase). The complex sum is a
  // vector whose angle is the circular mean and whose length indicates how
  // coherent the phases are.
  float sumRe = 0.0f;
  float sumIm = 0.0f;
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    float rad = channels[i].phaseDeg * 0.0174532925f;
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
    float weight = ch.coherenceWeight;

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

void loop() {
  bool midiReceived = false;
  for (uint8_t n = 0; n < MAX_MIDI_MESSAGES_PER_LOOP && usbMIDI.read(); n++) {
    midiReceived = true;
  }
  if (midiReceived) {
    blinkOnce(10);
  }
  blinkUpdate();

  unsigned long now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    unsigned long dtUs = now - ch.lastUs;
    ch.lastUs = now;

    ch.phaseDeg += ch.frequencyHz * 360.0f * ((float)dtUs / 1000000.0f);
    while (ch.phaseDeg >= 360.0f) ch.phaseDeg -= 360.0f;
  }

  applyPhaseCoherence();

  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    refreshOutput(channels[i]);
  }
}
