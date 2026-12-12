#include <math.h>

// Each PWM pin has 6 MIDI CC parameters:
//   base+1: frequency (0-127), logarithmic 0.1-50 Hz, 0 Hz = frozen phase
//   base+2: lower intensity (0-127), prevents full black
//   base+3: upper intensity (0-127)
//   base+4: duty cycle (0-127), default ~50%
//   base+5: rising edge steepness (0-127), 127 = instant, 64 = linear
//   base+6: falling edge steepness (0-127), 127 = instant, 64 = linear
// CC bases by pin: 3->10, 4->20, 6->30, 9->40, 10->50, 16->60, 17->70, 20->80, 22->90, 23->100

const uint8_t PWM_PINS[] = {3, 4, 6, 9, 10, 16, 17, 20, 22, 23};
const uint8_t NUM_CHANNELS = sizeof(PWM_PINS) / sizeof(PWM_PINS[0]);
const uint8_t CC_BASE_OFFSET = 10;  // the first group of MIDI CC numbers goes from 11-16
const uint8_t CC_STRIDE = 10;       // the second group of MIDI numbers starts 10 higher

const uint8_t PARAM_FREQUENCY = 1;
const uint8_t PARAM_LOWER     = 2;
const uint8_t PARAM_UPPER     = 3;
const uint8_t PARAM_DUTY      = 4;
const uint8_t PARAM_RISING    = 5;
const uint8_t PARAM_FALLING   = 6;

int ledPin = 13; // for feedback to the user

struct Channel {
  uint8_t pin;
  uint8_t lowerIntensity;
  uint8_t upperIntensity;
  uint8_t frequency;
  uint8_t dutyCycle;
  uint8_t risingEdgeSteepness;
  uint8_t fallingEdgeSteepness;
  float phaseDeg;
  unsigned long lastUs;
};

Channel channels[NUM_CHANNELS];
bool gate = true;

IntervalTimer blinkTimer;

void blinkOff() {
  digitalWrite(ledPin, LOW);
  blinkTimer.end();
}

void blinkOnce(long duration) {
  digitalWrite(ledPin, HIGH);
  blinkTimer.end();
  blinkTimer.begin(blinkOff, (unsigned long)duration * 500);  // one-shot: off after half duration
}

float edgeShape(float x, uint8_t steepness) {
  if (x <= 0.0f) return 0.0f;
  if (x >= 1.0f) return 1.0f;
  if (steepness >= 127) return 1.0f; // instant edge

  float s = steepness / 127.0f; // 0..~1
  // s=0 -> soft curve, s~0.5 -> linear (triangle at 50% duty), s->1 -> steep
  float exponent = powf(2.0f, (0.5f - s) * 4.0f);
  return powf(x, exponent);
}

void applyOutput(Channel &ch) {
  float duty = ch.dutyCycle / 127.0f; // 0..1
  float level01;

  if (duty <= 0.0f) {
    level01 = 0.0f;
  } else if (duty >= 1.0f) {
    level01 = 1.0f;
  } else {
    float p = ch.phaseDeg / 360.0f; // 0..1
    if (p < duty) {
      level01 = edgeShape(p / duty, ch.risingEdgeSteepness); // rise during on-phase
    } else {
      level01 = 1.0f - edgeShape((p - duty) / (1.0f - duty), ch.fallingEdgeSteepness); // fall during off-phase
    }
  }

  float out = ch.lowerIntensity + (ch.upperIntensity - ch.lowerIntensity) * level01;
  if (out < 0.0f) out = 0.0f;
  if (out > 255.0f) out = 255.0f;
  analogWrite(ch.pin, gate ? (int)(out + 0.5f) : 0);
}

void handleControlChange(byte channel, byte control, byte value) {
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    int base = CC_BASE_OFFSET + i * CC_STRIDE;
    int param = (int)control - base;
    if (param < 0 || param > 5) continue;

    Channel &ch = channels[i];
    switch (param) {
      case PARAM_LOWER:
        ch.lowerIntensity = map(value, 0, 127, 0, 255);
        break;
      case PARAM_UPPER:
        ch.upperIntensity = map(value, 0, 127, 0, 255);
        break;
      case PARAM_FREQUENCY:
        ch.frequency = value;
        break;
      case PARAM_DUTY:
        ch.dutyCycle = value;
        break;
      case PARAM_RISING:
        ch.risingEdgeSteepness = value;
        break;
      case PARAM_FALLING:
        ch.fallingEdgeSteepness = value;
        break;
    }
    applyOutput(ch);
    return;
  }
}

void handleNoteOn(byte channel, byte note, byte velocity) {
  gate = true;
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    applyOutput(channels[i]);
  }
}

void handleNoteOff(byte channel, byte note, byte velocity) {
  gate = false;
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    applyOutput(channels[i]);
  }
}

void setup() {
  pinMode(ledPin, OUTPUT);

  unsigned long now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    ch.pin = PWM_PINS[i];
    ch.lowerIntensity = 0;
    ch.upperIntensity = 255;
    ch.frequency = 64;
    ch.dutyCycle = 64; // ~50%
    ch.risingEdgeSteepness = 127;
    ch.fallingEdgeSteepness = 127;
    ch.phaseDeg = 0.0f;
    ch.lastUs = now;

    pinMode(ch.pin, OUTPUT);
    analogWriteFrequency(ch.pin, 46875);
  }
  analogWriteResolution(8);

  usbMIDI.setHandleNoteOff(handleNoteOff);
  usbMIDI.setHandleNoteOn(handleNoteOn);
  usbMIDI.setHandleControlChange(handleControlChange);

  for (int i = 0; i < 10; i++) {  // 10 Hz for 1 second
    blinkOnce(100);
    delay(100);
  }

  now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    channels[i].lastUs = now;
    applyOutput(channels[i]);
  }
}

void loop() {
  if (usbMIDI.read()) {
    blinkOnce(10);
  }

  unsigned long now = micros();
  for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
    Channel &ch = channels[i];
    unsigned long dtUs = now - ch.lastUs;
    ch.lastUs = now;

    float hz = 0.0f;
    if (ch.frequency > 0) {
      hz = 0.1f * powf(500.0f, (float)(ch.frequency - 1) / 126.0f); // 1-127 -> ~0.1-50 Hz
      if (hz < 0.1f) hz = 0.1f;
      if (hz > 50.0f) hz = 50.0f;
    }

    ch.phaseDeg += hz * 360.0f * ((float)dtUs / 1000000.0f);
    if (ch.phaseDeg >= 360.0f) ch.phaseDeg = fmodf(ch.phaseDeg, 360.0f);

    applyOutput(ch);
  }
}
