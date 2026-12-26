#ifndef _SIGNAL_H_
#define _SIGNAL_H_

#include <Arduino.h>
#include <Adafruit_DACX578.h>

#define USE_LOOKUP
#define M_2PI 6.28318530717958647692528676655900576

#ifdef USE_LOOKUP
#include "lookup.h"
#else
#include <math.h>
#endif

extern Adafruit_DACX578 dac0;
extern Adafruit_DACX578 dac1;
extern Adafruit_DACX578 dac2;

extern bool dac0Found;
extern bool dac1Found;
extern bool dac2Found;

extern const uint8_t addr0;  // open pads
extern const uint8_t addr1;  // left pads
extern const uint8_t addr2;  // right pads

// these define the sine waves
extern const float offset;    // Frequency for the first channel
extern const float stepsize;  // Frequency spacing between channels
extern const float dacoffset;     // Offset for the 12-bit DAC output (0 to 4095)
extern const float amplitude;     // Half of the full scale for 12-bit DAC output (0 to 4095)

// these will be updated according to the number of DACs found
extern uint8_t nchannels;
extern uint8_t dacBoard[24];
extern uint8_t dacChannel[24];
extern float frequency[24];
extern float phase[24];

void initializeDac();
void setFrequencies();
void updateChannel(uint32_t deltaTime, uint8_t channel);
void updateAll(uint32_t deltaTime);
void channelOff(uint8_t channel);
void allChannelsOff();

#endif  // _SIGNAL_H_