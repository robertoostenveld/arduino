#include "signal.h"

// ----------------------------------------------------------------------

void channelOff(uint8_t channel) {
  if (channel<0 || channel >= nchannels) {
    return;
  } else if (dacBoard[channel] == 0) {
    dac0.writeAndUpdateChannelValue(dacChannel[channel], offset);
  } else if (dacBoard[channel] == 1) {
    dac1.writeAndUpdateChannelValue(dacChannel[channel], offset);
  } else if (dacBoard[channel] == 2) {
    dac2.writeAndUpdateChannelValue(dacChannel[channel], offset);
  }
}

// ----------------------------------------------------------------------

void allChannelsOff() {
  for (uint8_t channel = 0; channel < nchannels; channel++) {
    channelOff(channel);
  }
}

// ----------------------------------------------------------------------

void updateAll(uint32_t deltaTime) {
  for (uint8_t channel = 0; channel < nchannels; channel++) {
    updateChannel(deltaTime, channel);
  }
}  // updateAll

// ----------------------------------------------------------------------

void updateChannel(uint32_t deltaTime, uint8_t channel) {
  // compute the time increments in radians
  float deltaTimeRad = deltaTime * (M_2PI / 1000000);

  // increment the phase according to the channel-specific frequency
  phase[channel] += frequency[channel] * deltaTimeRad;

  // compute the new value
#ifdef USE_LOOKUP
  uint16_t value = (float)(dacoffset + amplitude * ((float)lookup_nearest(phase[channel]) - 2048.0) / 2047.0);
#else
  uint16_t value = (float)(dacoffset + amplitude * sin(phase[channel]));
#endif

  // write the value to the corresponding channel of the corresponding dacBoard
  if (dacBoard[channel] == 0) {
    dac0.writeAndUpdateChannelValue(dacChannel[channel], value);
  } else if (dacBoard[channel] == 1) {
    dac1.writeAndUpdateChannelValue(dacChannel[channel], value);
  } else if (dacBoard[channel] == 2) {
    dac2.writeAndUpdateChannelValue(dacChannel[channel], value);
  }
}  // updateChannel

// ----------------------------------------------------------------------

void initializeDac() {
  // initialize the first DAC7578
  dac0Found = dac0.begin(addr0, &Wire);
  long initstart = millis();
  while (!dac0Found && (millis() - initstart < 2000)) {
    delay(200);
    dac0Found = dac0.begin(addr0, &Wire);
  }
  if (!dac0Found) {
    Serial.print("Failed to find dac0");
  } else {
    Serial.print("Initialized dac0");
  }
  Serial.print(" at address ");
  Serial.println(addr0, HEX);

  // initialize the second DACC7578
  dac1Found = dac1.begin(addr1, &Wire);
  initstart = millis();
  while (!dac1Found && (millis() - initstart < 2000)) {
    delay(200);
    dac1Found = dac1.begin(addr1, &Wire);
  }
  if (!dac1Found) {
    Serial.print("Failed to find dac1");
  } else {
    Serial.print("Initialized dac1");
  }
  Serial.print(" at address ");
  Serial.println(addr1, HEX);

  // initialize the third DACC7578
  dac2Found = dac2.begin(addr2, &Wire);
  initstart = millis();
  while (!dac2Found && (millis() - initstart < 2000)) {
    delay(200);
    dac2Found = dac2.begin(addr2, &Wire);
  }
  if (!dac2Found) {
    Serial.print("Failed to find dac2");
  } else {
    Serial.print("Initialized dac2");
  }
  Serial.print(" at address ");
  Serial.println(addr2, HEX);

  // update the channel-to-board mapping
  for (uint8_t channel = 0; channel < 24; channel++) {
    // if board 0 is not found, all its channels shift to the next board
    if (!dac0Found && dacBoard[channel] >= 0) {
      dacBoard[channel]++;
    }
    // if board 1 is not found, all its channels shift to the next board
    if (!dac1Found && dacBoard[channel] >= 1) {
      dacBoard[channel]++;
    }
    // if board 1 is not found, all its channels shift to the next board
    if (!dac2Found && dacBoard[channel] >= 2) {
      dacBoard[channel]++;
    }
  }

  // update the number of channels according to the number of DAC boards that were found
  nchannels = 8 * (dac0Found + dac1Found + dac2Found);
}  // initializeDac

// ----------------------------------------------------------------------

void setFrequencies() {
  // set the frequency for each channel
  for (uint8_t channel = 0; channel < nchannels; channel++) {
    frequency[channel] = offset + stepsize * channel;
    Serial.print("channel ");
    Serial.print(channel + 1);
    Serial.print(", board ");
    Serial.print(dacBoard[channel] + 1);
    Serial.print(", frequency ");
    Serial.print(frequency[channel]);
    Serial.println(" Hz");
  }
}  // setFrequencies

