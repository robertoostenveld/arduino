#ifndef _QUATERNIONFILTERS_H_
#define _QUATERNIONFILTERS_H_

#include <Arduino.h>

class MadgwickQuaternion {
public:
  MadgwickQuaternion();

  void update(float ax, float ay, float az, float gx, float gy, float gz,
              float mx, float my, float mz, float deltat);
  const float *getQ() const;

private:
  float beta;
  float q[4];
};

class MahonyQuaternion {
public:
  MahonyQuaternion();

  void update(float ax, float ay, float az, float gx, float gy, float gz,
              float mx, float my, float mz, float deltat);
  const float *getQ() const;

private:
  float Kp;
  float Ki;
  float eInt[3];
  float q[4];
};

// Backward-compatible singleton API. New code should instantiate a filter
// object when more than one independent AHRS state is needed.
void MadgwickQuaternionUpdate(float ax, float ay, float az, float gx, float gy,
                              float gz, float mx, float my, float mz,
                              float deltat);
void MahonyQuaternionUpdate(float ax, float ay, float az, float gx, float gy,
                            float gz, float mx, float my, float mz,
                            float deltat);
const float *getQ();

#endif  // _QUATERNIONFILTERS_H_
