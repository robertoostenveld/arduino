#ifndef _OSC_H_
#define _OSC_H_

#include <Arduino.h>
#include <WiFiUdp.h>

#include "webinterface.h"  // for MAX_CHANNELS

enum OscMsg {
  OSC_A,
  OSC_G,
  OSC_M,
  OSC_Q,
  OSC_ROLL,
  OSC_YAW,
  OSC_PITCH,
  OSC_TEMP,
  OSC_RATE,
  OSC_TIME,
  OSC_MSG_COUNT
};

extern const char* const oscPrefix[MAX_CHANNELS];
extern char oscAddress[MAX_CHANNELS][OSC_MSG_COUNT][16];

void oscInit(void);
void beginBundle(void);
void appendOscMessage(const char* address, const float* values, uint8_t count);
void appendOscMessage(const char* address, float value);
void sendBundle(WiFiUDP& udp, const IPAddress& ip, uint16_t port);

#endif  // _OSC_H_
