#include <math.h>

// the LaunchControl knobs start at 41, hence that is the lowest CC value we use
const byte CC_LOWER_INTENSITY = 41; // Lower intensity floor (0-127), prevents full black
const byte CC_UPPER_INTENSITY = 42; // Upper intensity (0-127)
const byte CC_FREQUENCY = 43;       // Strobe frequency 0-50 Hz, logarithmic (0 Hz = frozen phase)
const byte CC_DUTYCYCLE = 44;       // Strobe duty cycle (0-127), default ~50%
const byte CC_RISING_EDGE = 45;     // Rising edge steepness (0-127), 127 = instant, 64 = linear
const byte CC_FALLING_EDGE = 46;    // Falling edge steepness (0-127), 127 = instant, 64 = linear

int ledPin = 13;    // for feedback to the user
int strobePin = 16; // connected to a MOSFET that controls the stroboscope 

uint8_t lowerIntensity = 0;
uint8_t upperIntensity = 255;
uint8_t frequency = 64;
uint8_t dutyCycle = 64;  // ~50%
uint8_t risingEdgeSteepness = 127;
uint8_t fallingEdgeSteepness = 127;
bool gate = true;
float phaseDeg = 0.0f;
unsigned long lastUs = 0;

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

void applyOutput() {
  float duty = dutyCycle / 127.0f; // 0..1
  float level01;

  if (duty <= 0.0f) {
    level01 = 0.0f;
  } else if (duty >= 1.0f) {
    level01 = 1.0f;
  } else {
    float p = phaseDeg / 360.0f; // 0..1
    if (p < duty) {
      level01 = edgeShape(p / duty, risingEdgeSteepness); // rise during on-phase
    } else {
      level01 = 1.0f - edgeShape((p - duty) / (1.0f - duty), fallingEdgeSteepness); // fall during off-phase
    }
  }

  float out = lowerIntensity + (upperIntensity - lowerIntensity) * level01;
  if (out < 0.0f) out = 0.0f;
  if (out > 255.0f) out = 255.0f;
  analogWrite(strobePin, gate ? (int)(out + 0.5f) : 0);
}

void handleControlChange(byte channel, byte control, byte value) {
  if (control == CC_UPPER_INTENSITY) {
    upperIntensity = map(value, 0, 127, 0, 255);
  } else if (control == CC_LOWER_INTENSITY) {
    lowerIntensity = map(value, 0, 127, 0, 255);
  } else if (control == CC_FREQUENCY) {
    frequency = value;
  } else if (control == CC_DUTYCYCLE) {
    dutyCycle = value;
  } else if (control == CC_RISING_EDGE) {
    risingEdgeSteepness = value;
  } else if (control == CC_FALLING_EDGE) {
    fallingEdgeSteepness = value;
  }
  applyOutput();
}

void handleNoteOn(byte channel, byte note, byte velocity) {
  gate = true;
  applyOutput();
}

void handleNoteOff(byte channel, byte note, byte velocity) {
  gate = false;
  applyOutput();
}

void setup() {
  pinMode(strobePin, OUTPUT);
  pinMode(ledPin, OUTPUT);
  analogWriteFrequency(strobePin, 3750000);

  usbMIDI.setHandleNoteOff(handleNoteOff);
  usbMIDI.setHandleNoteOn(handleNoteOn);
  usbMIDI.setHandleControlChange(handleControlChange);

  for (int i = 0; i < 10; i++) {  // 10 Hz for 1 second
    blinkOnce(100);
    delay(100);
  }

  lastUs = micros();
  applyOutput();
}

void loop() {
  if (usbMIDI.read()) {
    blinkOnce(10);
  }

  unsigned long now = micros();
  unsigned long dtUs = now - lastUs;
  lastUs = now;

  float hz = 0.0f;
  if (frequency > 0) {
    hz = 0.1f * powf(500.0f, (float)(frequency - 1) / 126.0f); // 1-127 -> ~0.1-50 Hz
    if (hz < 0.1f) hz = 0.1f;
    if (hz > 50.0f) hz = 50.0f;
  }

  phaseDeg += hz * 360.0f * ((float)dtUs / 1000000.0f);
  if (phaseDeg >= 360.0f) phaseDeg = fmodf(phaseDeg, 360.0f);

  applyOutput();
}
