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

#if ARDUINO_USB_MODE != 0
#error "USB MIDI requires Tools > USB Mode to be set to USB-OTG (TinyUSB)"
#endif

#define I2C_SDA 2  // Grove port G2 on the M5AtomS3U
#define I2C_SCL 1  // Grove port G1 on the M5AtomS3U
#define I2C_ANGLE8_ADDR 0x43
#define I2C_ENCODER8_ADDR 0x41
#define I2C_SPEED 100000L
#define LED_FLASH 10        // how long the LED is yellow after sending a MIDI message
#define CONNECT_DELAY 2000  // the computer is not ready to receive immediately after connecting

USBMIDI_Interface midi;
M5_ANGLE8 angle8;
UNIT_8ENCODER encoder8;

enum device_t { DEVICE_NONE, DEVICE_ANGLE8, DEVICE_ENCODER8 };
device_t device = DEVICE_NONE;

bool sw;
uint8_t angle_value[8];       // latest knob positions, shared by MIDI channel 1 and 2
int32_t encoder_value[2][8];  // separate values for MIDI channel 1 and 2
bool button[8];               // button states for each encoder knob
bool lastbutton[8];
bool running = false;    // false during setup
bool connected = false;  // whether a computer is connected over USB
bool ready = false;      // MIDI is only sent when this is true
uint32_t connect_time = 0;
bool flashing = false;
uint32_t flash_start = 0;

// red during setup, blue while waiting for a USB connection, green when connected
void setLedColor() {
  if (!running)
    M5.Led.setAllColor(255, 0, 0);
  else if (connected)
    M5.Led.setAllColor(0, 255, 0);
  else
    M5.Led.setAllColor(0, 0, 255);
}

// blink yellow after sending MIDI message, updateLed() returns it to the status color
void flashLed() {
  M5.Led.setAllColor(255, 255, 0);
  flashing = true;
  flash_start = millis();
} // flashLed

void updateLed() {
  if (flashing && millis() - flash_start >= LED_FLASH) {
    setLedColor();
    flashing = false;
  }
} // updateLed

void updateSwitch(bool sw) {
  uint32_t rgb = 0x0000FF00 * sw;  // green or black
  if (device == DEVICE_ANGLE8) {
    angle8.setLEDColor(8, rgb, 64);
  } else if (device == DEVICE_ENCODER8) {
    encoder8.setLEDColor(8, rgb);
  }
} // updateSwitch

// convert the knob position to a MIDI value between 0 and 127
uint8_t readAngleValue(uint8_t knob) {
  return (255 - angle8.getAnalogInput(knob, _8bit)) / 2;
} // readAngleValue

void updateAngleLED(uint8_t knob, uint8_t value) {
  uint32_t rgb = (r[value] << 16) | (g[value] << 8) | (b[value] << 0);
  angle8.setLEDColor(knob, rgb, 64);
} // updateAngleLED

void updateAngleValue(bool sw, uint8_t knob, uint8_t value) {
  updateAngleLED(knob, value);

  if (ready) {
    // the switch allows selecting MIDI channel 1 or 2
    MIDIAddress controller = { knob, sw ? Channel_2 : Channel_1 };
    midi.sendControlChange(controller, value);
    flashLed();
  }

  Serial.print(sw);
  Serial.print(" ");
  Serial.print(knob);
  Serial.print(" ");
  Serial.println(value);
} // updateAngleValue

void updateEncoderLED(uint8_t knob, int32_t value) {
  uint8_t rb = (r[value] / 4), gb = g[value] / 4, bb = b[value] / 4;  // reduce the brightness
  uint32_t rgb = (rb << 16) | (gb << 8) | (bb << 0);
  encoder8.setLEDColor(knob, rgb);
} // updateEncoderLED

void updateEncoderValue(bool sw, uint8_t knob, int32_t value) {
  updateEncoderLED(knob, value);

  if (ready) {
    // the switch allows selecting MIDI channel 1 or 2
    MIDIAddress controller = { knob, sw ? Channel_2 : Channel_1 };
    midi.sendControlChange(controller, value);
    flashLed();
  }

  Serial.print(sw);
  Serial.print(" ");
  Serial.print(knob);
  Serial.print(" ");
  Serial.println(value);
} // updateEncoderValue

// send a note when the button has been pressed or released
void updateEncoderButton(bool sw, uint8_t knob, bool button) {
  if (ready && button != lastbutton[knob]) {
    lastbutton[knob] = button;
    MIDIAddress note = { knob, sw ? Channel_2 : Channel_1 };
    if (button) {
      midi.sendNoteOn(note, 127);
    } else {
      midi.sendNoteOff(note, 0);
    }
    flashLed();

    Serial.print(sw);
    Serial.print(" ");
    Serial.print(knob);
    Serial.print(" ");
    Serial.println(button);
  }
} // updateEncoderButton

// send all current values on the selected MIDI channel, this also updates the LEDs
void resendValues() {
  for (uint8_t knob = 0; knob < 8; knob++) {
    if (device == DEVICE_ANGLE8) {
      angle_value[knob] = readAngleValue(knob);
      updateAngleValue(sw, knob, angle_value[knob]);
    } else if (device == DEVICE_ENCODER8) {
      encoder8.setEncoderValue(knob, encoder_value[sw][knob]);
      updateEncoderValue(sw, knob, encoder_value[sw][knob]);
      updateEncoderButton(sw, knob, button[knob]);
    }
  } // for each knob
} // resendValues

// send the values of the MIDI channel that is not selected, without changing the LEDs
void resendOtherValues() {
  for (uint8_t knob = 0; knob < 8; knob++) {
    // the 8Angle has the same knob positions on both channels
    uint8_t value = (device == DEVICE_ANGLE8) ? angle_value[knob] : encoder_value[!sw][knob];
    midi.sendControlChange({ knob, sw ? Channel_1 : Channel_2 }, value);
  } // for each knob
} // resendOtherValues

// keep track of the USB connection and resend the values of both channels once connected
void updateConnection() {
  if (tud_ready() != connected) {
    connected = !connected;
    ready = false;
    connect_time = millis();
    flashing = false;
    setLedColor();
  }

  if (connected && !ready && millis() - connect_time >= CONNECT_DELAY) {
    ready = true;
    resendValues();
    resendOtherValues();
  }
} // updateConnection

// 8Encoder: set all CCs to 0 on both MIDI channels
// 8Angle: resend the knob positions on the currently selected MIDI channel
void blackout() {
  for (uint8_t knob = 0; knob < 8; knob++) {
    if (device == DEVICE_ANGLE8) {
      // the physical knob rotation cannot be changed, hence its current value is sent
      angle_value[knob] = readAngleValue(knob);
      updateAngleValue(sw, knob, angle_value[knob]);

    } else if (device == DEVICE_ENCODER8) {
      if (ready)
        midi.sendControlChange({ knob, sw ? Channel_1 : Channel_2 }, 0);  // the channel that is not selected

      // set the encoder value to 0 on both channels
      encoder_value[0][knob] = 0;
      encoder_value[1][knob] = 0;
      encoder8.setEncoderValue(knob, 0);
      updateEncoderValue(sw, knob, 0);
    }
  } // for each knob
} // blackout

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  Serial.println("setup start");
  M5.Led.setBrightness(64);
  M5.Led.setAllColor(255, 0, 0);  // red while setting up

  // start MIDI before probing, so that it does not depend on a unit being connected
  Control_Surface.begin();

  while (device == DEVICE_NONE) {
    if (angle8.begin(I2C_ANGLE8_ADDR, I2C_SDA, I2C_SCL, I2C_SPEED)) {
      device = DEVICE_ANGLE8;
      Serial.println("angle8 connect OK");
    } else if (encoder8.begin(&Wire, I2C_ENCODER8_ADDR, I2C_SDA, I2C_SCL, I2C_SPEED)) {
      device = DEVICE_ENCODER8;
      Serial.println("encoder8 connect OK");
    } else {
      Serial.println("angle8/encoder8 connect error");
      M5.Led.setAllColor(255, 0, 0);  // blink red as long as no unit is found
      delay(100);
      M5.Led.setAllColor(0, 0, 0);
      delay(100);
    }
  }

  if (device == DEVICE_ANGLE8) {
    sw = angle8.getDigitalInput();
    updateSwitch(sw);

    for (uint8_t knob = 0; knob < 8; knob++) {
      angle_value[knob] = readAngleValue(knob);
      updateAngleValue(sw, knob, angle_value[knob]);
    }

  } else if (device == DEVICE_ENCODER8) {
    sw = encoder8.getSwitchStatus();
    updateSwitch(sw);

    for (uint8_t knob = 0; knob < 8; knob++) {
      encoder_value[0][knob] = 0;
      encoder_value[1][knob] = 0;
      button[knob] = false;
      lastbutton[knob] = false;
      encoder8.setEncoderValue(knob, encoder_value[sw][knob]);
      updateEncoderValue(sw, knob, encoder_value[sw][knob]);
    }
  } // which device

  running = true;
  setLedColor();  // blue until connected
  Serial.println("setup done");
} // setup

void loop() {
  M5.update();
  Control_Surface.loop();
  updateLed();
  updateConnection();

  if (M5.BtnA.wasPressed()) {
    blackout();
  }

  if (device == DEVICE_ANGLE8) {
    bool newsw = angle8.getDigitalInput();
    if (newsw != sw) {
      // the MIDI channel switch has changed, update the switch state and LEDs
      updateSwitch(newsw);
      sw = newsw;

      resendValues();
    } // if switch changed

    // check for changes in the angle knob positions and update accordingly
    for (uint8_t knob = 0; knob < ANGLE8_TOTAL_ADC; knob++) {
      uint8_t newvalue = readAngleValue(knob);
      if (angle_value[knob] != newvalue) {
        angle_value[knob] = newvalue;
        updateAngleValue(sw, knob, angle_value[knob]);
      }
    } // for each angle knob

  } else if (device == DEVICE_ENCODER8) {
    bool newsw = encoder8.getSwitchStatus();
    if (newsw != sw) {
      // the MIDI channel switch has changed, update the switch state and LEDs
      updateSwitch(newsw);
      sw = newsw;

      resendValues();  // restores the values of the selected channel
    } // if switch changed

    // check for changes in the encoder button states and update accordingly
    for (uint8_t knob = 0; knob < 8; knob++) {
      bool newbutton = !encoder8.getButtonStatus(knob);  // the pushbutton seems to be inverted
      if (button[knob] != newbutton) {
        button[knob] = newbutton;
        updateEncoderButton(sw, knob, button[knob]);
      }
    } // for each encoder button

    // check for changes in the encoder values and update accordingly
    for (uint8_t knob = 0; knob < 8; knob++) {
      int32_t newvalue = encoder8.getEncoderValue(knob);
      if (encoder_value[sw][knob] != newvalue) {
        if (newvalue < 0) {
          newvalue = 0;
          encoder8.setEncoderValue(knob, newvalue);
        } else if (newvalue > 127) {
          newvalue = 127;
          encoder8.setEncoderValue(knob, newvalue);
        }
        encoder_value[sw][knob] = newvalue;
        updateEncoderValue(sw, knob, encoder_value[sw][knob]);
      }
    } // for each encoder knob

  } // which device
} // loop
