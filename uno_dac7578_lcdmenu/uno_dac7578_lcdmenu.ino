/* 
 * Sketch for an Arduino Uno or Leonardo connected to two Adafruit DAC7578 modules. 
 * 
 * This implements a MEG phantom driver, controlling a small current through up to 24 magnetic
 * dipole or equivalent current dipole sources, thereby generating small magnetic fields 
 * that can be recorded using an OPM or SQUID-based MEG system.
 *
 * See 
 *   https://store.arduino.cc/products/arduino-uno-rev3-smd
 *   https://store.arduino.cc/products/arduino-leonardo-with-headers
 *   https://learn.adafruit.com/adafruit-dac7578-8-x-channel-12-bit-i2c-dac
 */

#include <Adafruit_DACX578.h>
#include <Adafruit_I2CDevice.h>

#include "blink_led.h"
#include "signal.h"

Adafruit_DACX578 dac0(12);
Adafruit_DACX578 dac1(12);
Adafruit_DACX578 dac2(12);

bool dac0Found = false;
bool dac1Found = false;
bool dac2Found = false;

const uint8_t addr0 = 0x4C;  // open pads
const uint8_t addr1 = 0x48;  // left pads
const uint8_t addr2 = 0x4A;  // right pads

// these define the sine waves
const float offset = 1;        // Frequency for the first channel
const float stepsize = 1.0;    // Frequency spacing between channels
const float dacoffset = 2048;  // Offset for the 12-bit DAC output (0 to 4095)
const float amplitude = 2047;  // Half of the full scale for 12-bit DAC output (0 to 4095)

const uint32_t sampleTime = 5000;  // Approximate time between samples, in microseconds
const uint32_t feedbackTime = -1;  // Time between serial feedback, in microseconds (-1 for no feedback)

// these will be updated according to the number of DACs found
uint8_t nchannels = 24;
uint8_t dacBoard[24] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2 };
uint8_t dacChannel[24] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7 };
float frequency[24] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
float phase[24] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

enum Status {
  STATUS_RUNNING,
  STATUS_STOPPED
};

enum Mode {
  MODE_SEQUENTIAL,
  MODE_SIMULTANEOUS
};

uint8_t status = STATUS_RUNNING;
uint8_t mode = MODE_SEQUENTIAL;
uint32_t startTime;
uint8_t currentChannel = -1;  // negative on purpose, it will be incremented on the first iteration
float duration = 2.0;
bool repeat = false;

// ----------------------------------------------------------------------

void setup() {
  // allow some time for reprogramming
  delay(2000);

  // blink rapidly, this will continue indefinitely when the setup fails
  ledInit();
  ledFast();

  Serial.begin(115200);
  while (!Serial && (millis() < 3000)) {
    // wait for the serial interface to start, but not longer than 3 seconds
    delay(200);
  }

  Serial.println("-------------------------------");
  Serial.println("Arduino dac7578 sine wave generator");
  Serial.print("Firmware version ");
  Serial.print(__TIME__);
  Serial.print(" / ");
  Serial.println(__DATE__);

  // blink slowly for the rest of the time
  if (nchannels > 0) {
    ledSlow();
  }

  // The Arduino Uno and Leonardo default to an I2C clock speed of 100 kHz but support a maximum clock speed of 400 kHz
  Wire.setClock(400000);

  initializeDac();
  setFrequencies();
  allChannelsOff();  // ensure all channels are off at startup
  startTime = 0;
}  // setup

// ----------------------------------------------------------------------

void loop() {
  static uint32_t lastSample = micros();
  static uint32_t lastFeedback = micros();

  nchannels = 2;
  // this is needed to keep the LED blinking
  blink.update();

  if (status == STATUS_STOPPED) {
    return;

  } else if (status == STATUS_RUNNING) {
    uint32_t currentTime = micros();
    uint32_t deltaTime = currentTime - lastSample;

    if (deltaTime >= sampleTime) {
      if (mode == MODE_SEQUENTIAL) {
        if (startTime == 0) {
          channelOff(currentChannel);
          currentChannel = (currentChannel + 1) % nchannels;
          startTime = currentTime;
          updateChannel(deltaTime, currentChannel);
          Serial.print("Starting channel ");
          Serial.println(currentChannel + 1);
        } else if ((currentTime - startTime) < duration * 1000000) {
          updateChannel(deltaTime, currentChannel);
        } else if ((currentTime - startTime) >= duration * 1000000) {
          if (currentChannel < (nchannels - 1)) {
            channelOff(currentChannel);
            currentChannel = (currentChannel + 1) % nchannels;
            startTime = currentTime;
            updateChannel(deltaTime, currentChannel);
            Serial.print("Starting channel ");
            Serial.println(currentChannel + 1);
          } else if (repeat) {
            startTime = 0;
            currentChannel = -1;  // negative on purpose, it will be incremented on the first iteration
            status = STATUS_RUNNING;
            Serial.println("Restarting");
          } else {
            startTime = 0;
            currentChannel = -1;  // negative on purpose, it will be incremented on the first iteration
            status = STATUS_STOPPED;
            Serial.println("Stopper");
          }
        }

      } else if (mode == MODE_SIMULTANEOUS) {
        updateAll(deltaTime);
        if (startTime == 0) {
          startTime = currentTime;
          updateAll(deltaTime);
          Serial.println("Starting all channels");
        } else if ((currentTime - startTime) < duration) {
          updateAll(deltaTime);
        } else if (!repeat && (currentTime - startTime) >= duration) {
          status = STATUS_STOPPED;
          startTime = 0;
          currentChannel = -1;  // negative on purpose, it will be incremented on the first iteration
          Serial.println("Stopped");
        }
      }
      lastSample = currentTime;
    }  // if deltaTime
  }    // if status
}  // loop
