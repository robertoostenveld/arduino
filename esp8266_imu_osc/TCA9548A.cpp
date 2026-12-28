#include "TCA9548A.h"

TCA9548A::TCA9548A(void) {
}

TCA9548A::~TCA9548A(void) {
}

void TCA9548A::select(uint8_t channel) {
  if (channel > 7) return;
  Wire.beginTransmission(TCA9548A_ADDRESS);
  Wire.write(1 << channel);
  Wire.endTransmission();
}

void TCA9548A::disable(void) {
  Wire.beginTransmission(TCA9548A_ADDRESS);
  Wire.write(0);  // no channel selected
  Wire.endTransmission();
}
