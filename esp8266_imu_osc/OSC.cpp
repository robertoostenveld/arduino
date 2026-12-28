#include "OSC.h"

const char* const oscPrefix[MAX_CHANNELS] = {
  "/imu1", "/imu2", "/imu3", "/imu4", "/imu5", "/imu6", "/imu7", "/imu8"
};
static const char* const oscSuffix[OSC_MSG_COUNT] = {
  "/a", "/g", "/m", "/q", "/roll", "/yaw", "/pitch", "/temp", "/rate", "/time"
};
char oscAddress[MAX_CHANNELS][OSC_MSG_COUNT][16];

static uint8_t txBuffer[512];
static size_t txLength = 0;

void oscInit() {
  for (int i = 0; i < MAX_CHANNELS; i++) {
    for (int j = 0; j < OSC_MSG_COUNT; j++) {
      snprintf(oscAddress[i][j], sizeof(oscAddress[i][j]), "%s%s", oscPrefix[i], oscSuffix[j]);
    }
  }
}

static void appendBytes(const uint8_t* data, size_t size) {
  if (txLength + size > sizeof(txBuffer))
    return;
  memcpy(txBuffer + txLength, data, size);
  txLength += size;
}

static void appendU32(uint32_t value) {
  uint8_t b[4] = { (uint8_t)(value >> 24), (uint8_t)(value >> 16), (uint8_t)(value >> 8), (uint8_t)value };
  appendBytes(b, sizeof(b));
}

void appendOscMessage(const char* address, const float* values, uint8_t count) {
  static const uint8_t zero = 0;
  size_t msgStart = txLength;

  appendU32(0);

  size_t addrLen = strlen(address) + 1;
  appendBytes((const uint8_t*)address, addrLen);
  for (size_t pad = (4 - (addrLen & 3)) & 3; pad > 0; pad--)
    appendBytes(&zero, 1);

  uint8_t typeTag[8] = { ',' };
  for (uint8_t i = 0; i < count; i++)
    typeTag[1 + i] = 'f';
  typeTag[1 + count] = 0;
  appendBytes(typeTag, ((2 + count + 3) / 4) * 4);

  for (uint8_t i = 0; i < count; i++) {
    uint32_t bits;
    memcpy(&bits, &values[i], sizeof(bits));
    appendU32(bits);
  }

  uint32_t msgSize = txLength - msgStart - 4;
  txBuffer[msgStart] = (uint8_t)(msgSize >> 24);
  txBuffer[msgStart + 1] = (uint8_t)(msgSize >> 16);
  txBuffer[msgStart + 2] = (uint8_t)(msgSize >> 8);
  txBuffer[msgStart + 3] = (uint8_t)msgSize;
}

void appendOscMessage(const char* address, float value) {
  appendOscMessage(address, &value, 1);
}

void beginBundle() {
  static const uint8_t header[16] = {
    '#', 'b', 'u', 'n', 'd', 'l', 'e', 0,
    0, 0, 0, 0, 0, 0, 0, 1
  };
  txLength = 0;
  appendBytes(header, sizeof(header));
}

void sendBundle(WiFiUDP& udp, const IPAddress& ip, uint16_t port) {
  udp.beginPacket(ip, port);
  udp.write(txBuffer, txLength);
  udp.endPacket();
}
