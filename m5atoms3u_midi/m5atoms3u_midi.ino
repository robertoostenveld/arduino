/*
   This is a sketch for an M5AtomS3U controller connected to either an 8Angle input module or an 8Encoder unit.
   It detects which unit is connected over I2C and provides MIDI control change (CC) messages over USB.

   See https://robertoostenveld.nl/low-cost-8-channel-midi-controller/
*/

#include <M5Unified.h>        // https://github.com/m5stack/M5Unified
#include <M5_ANGLE8.h>        // https://github.com/m5stack/M5Unit-8Angle
#include <UNIT_8ENCODER.h>    // https://github.com/m5stack/M5Unit-8Encoder
#include <Control_Surface.h>  // https://github.com/tttapa/Control-Surface
#include "colormap.h"

#define I2C_SDA 2  // Grove port G2 on the M5AtomS3U
#define I2C_SCL 1  // Grove port G1 on the M5AtomS3U
#define I2C_ANGLE8_ADDR 0x43
#define I2C_ENCODER8_ADDR 0x41
#define I2C_SPEED 4000000L
#define MIDI_DELAY 10  // do not send the MIDI messages too fast/frequent

USBMIDI_Interface midi;
M5_ANGLE8 angle8;
UNIT_8ENCODER encoder8;

enum device_t { DEVICE_NONE, DEVICE_ANGLE8, DEVICE_ENCODER8 };
device_t device = DEVICE_NONE;

bool sw;
uint8_t angle_value[8];
int32_t encoder_value[8];
bool button[8];
bool lastbutton[8];

void updateSwitch(bool sw) {
  uint32_t rgb = 0x0000FF00 * sw;  // green or black
  if (device == DEVICE_ANGLE8) {
    angle8.setLEDColor(8, rgb, 64);
  } else if (device == DEVICE_ENCODER8) {
    encoder8.setLEDColor(8, rgb);
  }
}

void updateAngleValue(bool sw, uint8_t knob, uint8_t value) {
  uint32_t rgb = (r[value] << 16) | (g[value] << 8) | (b[value] << 0);
  angle8.setLEDColor(knob, rgb, 64);

  // the switch allows selecting MIDI channel 1 or 2
  MIDIAddress controller = { knob, sw ? Channel_2 : Channel_1 };
  midi.sendControlChange(controller, value);

  Serial.print(sw);
  Serial.print(" ");
  Serial.print(knob);
  Serial.print(" ");
  Serial.println(value);
  delay(MIDI_DELAY);
}

void updateEncoderValue(bool sw, uint8_t knob, int32_t value, bool button) {
  uint8_t rb = (r[value] / 4), gb = g[value] / 4, bb = b[value] / 4;  // reduce the brightness
  uint32_t rgb = (rb << 16) | (gb << 8) | (bb << 0);
  encoder8.setLEDColor(knob, rgb);

  // the switch allows selecting MIDI channel 1 or 2
  MIDIAddress controller = { knob, sw ? Channel_2 : Channel_1 };
  midi.sendControlChange(controller, value);

  if (button != lastbutton[knob]) {
    lastbutton[knob] = button;
    if (button) {
      midi.sendNoteOn(controller, 127);
    } else {
      midi.sendNoteOff(controller, 0);
    }
  }

  Serial.print(sw);
  Serial.print(" ");
  Serial.print(knob);
  Serial.print(" ");
  Serial.print(value);
  Serial.print(" ");
  Serial.println(button);
  delay(MIDI_DELAY);
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin();
  Serial.println("setup start");

  while (device == DEVICE_NONE) {
    if (angle8.begin(I2C_ANGLE8_ADDR, I2C_SDA, I2C_SCL, I2C_SPEED)) {
      device = DEVICE_ANGLE8;
      Serial.println("angle8 connect OK");
    } else if (encoder8.begin(&Wire, I2C_ENCODER8_ADDR, I2C_SDA, I2C_SCL, I2C_SPEED)) {
      device = DEVICE_ENCODER8;
      Serial.println("encoder8 connect OK");
    } else {
      Serial.println("angle8/encoder8 connect error");
      delay(100);
    }
  }

  Control_Surface.begin();
  esp_log_level_set("i2c.master", ESP_LOG_NONE);  // see https://github.com/espressif/arduino-esp32/issues/11787

  if (device == DEVICE_ANGLE8) {
    sw = angle8.getDigitalInput();
    updateSwitch(sw);

    for (uint8_t knob = 0; knob < 8; knob++) {
      angle_value[knob] = (255 - angle8.getAnalogInput(knob, _8bit)) / 2;
      updateAngleValue(sw, knob, angle_value[knob]);
    }
  } else if (device == DEVICE_ENCODER8) {
    sw = encoder8.getSwitchStatus();
    updateSwitch(sw);

    for (uint8_t knob = 0; knob < 8; knob++) {
      encoder_value[knob] = 0;
      button[knob] = false;
      lastbutton[knob] = false;
      encoder8.setEncoderValue(knob, encoder_value[knob]);
      updateEncoderValue(sw, knob, encoder_value[knob], button[knob]);
    }
  }

  Serial.println("setup done");
}

void loop() {
  M5.update();
  Control_Surface.loop();

  if (device == DEVICE_ANGLE8) {
    bool newsw = angle8.getDigitalInput();
    if (newsw != sw) {
      updateSwitch(newsw);
      sw = newsw;
    }

    for (uint8_t knob = 0; knob < ANGLE8_TOTAL_ADC; knob++) {
      uint16_t newvalue = (255 - angle8.getAnalogInput(knob, _8bit)) / 2;
      if (angle_value[knob] != newvalue) {
        angle_value[knob] = newvalue;
        updateAngleValue(sw, knob, angle_value[knob]);
      }
    }
  } else if (device == DEVICE_ENCODER8) {
    bool newsw = encoder8.getSwitchStatus();
    if (newsw != sw) {
      updateSwitch(newsw);
      sw = newsw;
    }

    for (uint8_t knob = 0; knob < 8; knob++) {
      bool newbutton = !encoder8.getButtonStatus(knob);  // the pushbutton seems to be inverted
      if (button[knob] != newbutton) {
        button[knob] = newbutton;
        updateEncoderValue(sw, knob, encoder_value[knob], button[knob]);
      }
    }

    for (uint8_t knob = 0; knob < 8; knob++) {
      int32_t newvalue = encoder8.getEncoderValue(knob);
      if (encoder_value[knob] != newvalue) {
        if (newvalue < 0) {
          newvalue = 0;
          encoder8.setEncoderValue(knob, newvalue);
        } else if (newvalue > 127) {
          newvalue = 127;
          encoder8.setEncoderValue(knob, newvalue);
        }
        encoder_value[knob] = newvalue;
        updateEncoderValue(sw, knob, encoder_value[knob], button[knob]);
      }
    }
  }
}
