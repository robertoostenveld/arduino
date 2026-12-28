/*
  This sketch is for an ESP8266 connected to an TCA9548A I2C multiplexer,
  which in turn connects to multiple MPU9250 inertial motion units (IMUs).

  It reads the acceletometer, gyroscope and magnetometer data from the
  IMUs and computes AHRS (yaw/pitch/roll) parameters. All data is combined
  and sent over UDP using the OSC protocol.

  It uses WIFiManager for initial configuration and includes a web-interface
  that allows to monitor and change parameters.

  The status of the wifi connection, http server and the IMU data transmission
  is indicated by a RDB led that blinks Red, Green or Blue.

*/

#include <Arduino.h>
#include <ESP8266WiFi.h>  // https://github.com/esp8266/Arduino
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <WiFiManager.h>  // https://github.com/tzapu/WiFiManager
#include <WiFiUDP.h>

#include "I2Cscan.h"
#include "TCA9548A.h"
#include "MPU9250.h"
#include "quaternionFilters.h"
#include "webinterface.h"
#include "rgb_led.h"

#define debugLevel 1  // 0 = silent, 1 = blink led, 2 = print on serial console

// this allows some sections of the code to be disabled for debugging purposes
#define ENABLE_WEBINTERFACE
#define ENABLE_MDNS
#define ENABLE_IMU

// Use either of these to select which I2C address your device is using
#define MPU9250_ADDRESS MPU9250_ADDRESS_AD0
// #define MPU9250_ADDRESS MPU9250_ADDRESS_AD1

ESP8266WebServer server(80);
const char* host = "IMU-OSC";
const char* version = __DATE__ " / " __TIME__;

TCA9548A tca;
MPU9250 mpu[MAX_SENSORS];
MahonyQuaternion ahrs[MAX_SENSORS];  // either MahonyQuaternion or MadgwickQuaternion

const char* const oscPrefix[MAX_SENSORS] = {
  "/imu1", "/imu2", "/imu3", "/imu4", "/imu5", "/imu6", "/imu7", "/imu8"
};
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
const char* const oscSuffix[OSC_MSG_COUNT] = {
  "/a", "/g", "/m", "/q", "/roll", "/yaw", "/pitch", "/temp", "/rate", "/time"
};
char oscAddress[MAX_SENSORS][OSC_MSG_COUNT][16];

// UDP destination address, these will be changed according to the configuration
IPAddress outIp(192, 168, 1, 100);
const unsigned int inPort = 9000;
WiFiUDP Udp;
static uint8_t txBuffer[512];
static size_t txLength = 0;

float rate = 0.0f;
static float sensorRate[MAX_SENSORS];
static uint32_t rateWindowStart[MAX_SENSORS];
static uint16_t rateWindowCount[MAX_SENSORS];
uint32_t Now = 0;
uint32_t lastDisplay = 0;
static uint16_t sampleCount[MAX_SENSORS];

// keep track of the timing of the web interface
long tic_web = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    ;
  }

  Serial.print("\n[esp8266_imu_osc / ");
  Serial.print(__DATE__ " / " __TIME__);
  Serial.println("]");

  for (int i = 0; i < MAX_SENSORS; i++) {
    for (int j = 0; j < OSC_MSG_COUNT; j++) {
      snprintf(oscAddress[i][j], sizeof(oscAddress[i][j]), "%s%s", oscPrefix[i], oscSuffix[j]);
    }
  }

  WiFi.hostname(host);
  WiFi.begin();

  pinMode(0, OUTPUT);    // RESET=D3=0
  digitalWrite(0, LOW);  // reset on
  delay(10);
  digitalWrite(0, HIGH);  // reset off

  Wire.begin(5, 4);  // SDA=D1=5, SCL=D2=4
  Wire.setClock(400000L);

  SPIFFS.begin();

  // Used for OSC
  Udp.begin(inPort);

  ledInit();

  if (loadConfig()) {
    ledYellow();
    delay(1000);
  } else {
    ledRed();
    delay(1000);
  }

  if (WiFi.status() != WL_CONNECTED)
    ledRed();

  WiFiManager wifiManager;
  wifiManager.setAPStaticIPConfig(IPAddress(192, 168, 1, 1), IPAddress(192, 168, 1, 1), IPAddress(255, 255, 255, 0));
  wifiManager.autoConnect(host);
  Serial.println("connected");

  if (WiFi.status() == WL_CONNECTED)
    ledGreen();

#ifdef ENABLE_WEBINTERFACE
  // this serves all URIs that can be resolved to a file on the SPIFFS filesystem
  server.onNotFound(handleNotFound);

  server.on("/", HTTP_GET, []() {
    tic_web = millis();
    handleRedirect("/index.html");
  });

  server.on("/defaults", HTTP_GET, []() {
    tic_web = millis();
    Serial.println("handleDefaults");
    handleStaticFile("/reload_success.html");
    defaultConfig();
    saveConfig();
    server.close();
    server.stop();
    ESP.restart();
  });

  server.on("/reconnect", HTTP_GET, []() {
    tic_web = millis();
    Serial.println("handleReconnect");
    handleStaticFile("/reload_success.html");
    ledRed();
    server.close();
    server.stop();
    delay(5000);
    WiFiManager wifiManager;
    wifiManager.resetSettings();
    wifiManager.setAPStaticIPConfig(IPAddress(192, 168, 1, 1), IPAddress(192, 168, 1, 1), IPAddress(255, 255, 255, 0));
    wifiManager.startConfigPortal(host);
    Serial.println("connected");
    server.begin();
    if (WiFi.status() == WL_CONNECTED)
      ledGreen();
  });

  server.on("/restart", HTTP_GET, []() {
    tic_web = millis();
    Serial.println("handleRestart");
    handleStaticFile("/reload_success.html");
    ledRed();
    server.close();
    server.stop();
    SPIFFS.end();
    delay(5000);
    ESP.restart();
  });

  server.on("/dir", HTTP_GET, [] {
    tic_web = millis();
    handleDirList();
  });

  server.on("/json", HTTP_PUT, [] {
    tic_web = millis();
    handleJSON();
  });

  server.on("/json", HTTP_POST, [] {
    tic_web = millis();
    handleJSON();
  });

  server.on("/json", HTTP_GET, [] {
    tic_web = millis();
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    N_CONFIG_TO_JSON(sensors, "sensors");
    N_CONFIG_TO_JSON(decimate, "decimate");
    N_CONFIG_TO_JSON(raw, "raw");
    N_CONFIG_TO_JSON(ahrs, "ahrs");
    N_CONFIG_TO_JSON(quaternion, "quaternion");
    N_CONFIG_TO_JSON(temperature, "temperature");
    N_CONFIG_TO_JSON(rate, "rate");
    N_CONFIG_TO_JSON(time, "time");
    F_CONFIG_TO_JSON(declination, "declination");
    S_CONFIG_TO_JSON(destination, "destination");
    N_CONFIG_TO_JSON(port, "port");
    root["version"] = version;
    root["uptime"] = long(millis() / 1000);
    root["rate"] = rate;
    String str;
    serializeJson(doc, str);
    server.setContentLength(str.length());
    server.send(200, "application/json", str);
  });

  server.on("/update", HTTP_GET, [] {
    tic_web = millis();
    handleStaticFile("/update.html");
  });

  server.on("/update", HTTP_POST, handleUpdate1, handleUpdate2);

  // start the web server
  server.begin();
#endif

#ifdef ENABLE_MDNS
  // announce the hostname and web server through zeroconf
  MDNS.begin(host);
  MDNS.addService("http", "tcp", 80);
#endif

#ifdef ENABLE_IMU

  // Look for I2C devices on the bus
  ledBlack();
  I2Cscan();

  byte status = 0;
  for (int i = 0; i < config.sensors; i++) {
    Serial.println("====================================================");
    Serial.print(F("initializing "));
    Serial.println(oscPrefix[i]);
    tca.select(i);

    // Read the WHO_AM_I register, this is a good test of communication
    byte c = mpu[i].readByte(MPU9250_ADDRESS, WHO_AM_I_MPU9250);
    Serial.print(F("MPU9250 I am 0x"));
    Serial.print(c, HEX);
    Serial.print(F(" I should be 0x"));
    Serial.println(0x71, HEX);

    // WHO_AM_I should be 0x71 for MPU9250 or 0x73 for MPU9255
    if ((c == 0x71) || (c == 0x73)) {
      ledMagenta();
      Serial.println(F("MPU9250 is online..."));

      // Start by performing self test and reporting values
      mpu[i].MPU9250SelfTest(mpu[i].selfTest);
      Serial.print(F("x-axis self test: acceleration trim within : "));
      Serial.print(mpu[i].selfTest[0], 1);
      Serial.println("% of factory value");
      Serial.print(F("y-axis self test: acceleration trim within : "));
      Serial.print(mpu[i].selfTest[1], 1);
      Serial.println("% of factory value");
      Serial.print(F("z-axis self test: acceleration trim within : "));
      Serial.print(mpu[i].selfTest[2], 1);
      Serial.println("% of factory value");
      Serial.print(F("x-axis self test: gyration trim within : "));
      Serial.print(mpu[i].selfTest[3], 1);
      Serial.println("% of factory value");
      Serial.print(F("y-axis self test: gyration trim within : "));
      Serial.print(mpu[i].selfTest[4], 1);
      Serial.println("% of factory value");
      Serial.print(F("z-axis self test: gyration trim within : "));
      Serial.print(mpu[i].selfTest[5], 1);
      Serial.println("% of factory value");
      ledBlack();

      // Calibrate gyro and accelerometers, load biases in bias registers
      // mpu[i].calibrateMPU9250(mpu[i].gyroBias, mpu[i].accelBias);

      mpu[i].initMPU9250();
      // Initialize device for active mode read of acclerometer, gyroscope, and temperature
      Serial.println("MPU9250 initialized for active data mode....");

      // Read the WHO_AM_I register of the magnetometer, this is a good test of communication
      byte d = mpu[i].readByte(AK8963_ADDRESS, WHO_AM_I_AK8963);
      Serial.print("AK8963 ");
      Serial.print("I am 0x");
      Serial.print(d, HEX);
      Serial.print(" I should be 0x");
      Serial.println(0x48, HEX);

      if (d != 0x48) {
        status++;
      }

      // Get magnetometer calibration from AK8963 ROM
      mpu[i].initAK8963(mpu[i].factoryMagCalibration);
      // Initialize device for active mode read of magnetometer
      Serial.println("AK8963 initialized for active data mode....");

      //  Serial.println("Calibration values: ");
      Serial.print("X-Axis factory magnetometer adjustment value ");
      Serial.println(mpu[i].factoryMagCalibration[0], 2);
      Serial.print("Y-Axis factory magnetometer adjustment value ");
      Serial.println(mpu[i].factoryMagCalibration[1], 2);
      Serial.print("Z-Axis factory magnetometer adjustment value ");
      Serial.println(mpu[i].factoryMagCalibration[2], 2);

      // Get sensor resolutions, only need to do this once
      mpu[i].getAres();
      mpu[i].getGres();
      mpu[i].getMres();

    }  // if (c == 0x71)
    else {
      status++;
    }

    if (status) {
      Serial.println("not present");
      config.sensors = i;  // the index starts at 0
      break;
    }
  }  // for each sensor
#endif

  Serial.println("====================================================");
  Serial.println("Setup done");
  Serial.println("====================================================");
}

bool readNewMagData(MPU9250& imu, int16_t* destination) {
  uint8_t rawData[8];
  imu.readBytes(AK8963_ADDRESS, AK8963_ST1, 8, rawData);
  if (!(rawData[0] & 0x01))
    return false;
  if (rawData[7] & 0x08)
    return false;

  destination[0] = ((int16_t)rawData[2] << 8) | rawData[1];
  destination[1] = ((int16_t)rawData[4] << 8) | rawData[3];
  destination[2] = ((int16_t)rawData[6] << 8) | rawData[5];
  return true;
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

static void appendOscMessage(const char* address, const float* values, uint8_t count) {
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

static void appendOscMessage(const char* address, float value) {
  appendOscMessage(address, &value, 1);
}

static void beginBundle() {
  static const uint8_t header[16] = {
    '#', 'b', 'u', 'n', 'd', 'l', 'e', 0,
    0, 0, 0, 0, 0, 0, 0, 1
  };
  txLength = 0;
  appendBytes(header, sizeof(header));
}

void loop() {
#ifdef ENABLE_WEBINTERFACE
  server.handleClient();
#endif

#ifdef ENABLE_MDNS
  MDNS.update();
#endif

  if (WiFi.status() != WL_CONNECTED) {
    ledRed();
  } else if ((millis() - tic_web) < 3000) {
    // serving content on the http interface takes a lot of resources and
    // messes up the regular timing of the acquisition and transmission
    ledBlue();
  }

#ifdef ENABLE_IMU
  bool sampled = false;
  const int sensorCount = config.sensors;
  static int startIndex = 0;

  for (int k = 0; k < sensorCount; k++) {
    int i = startIndex + k;
    if (i >= sensorCount)
      i -= sensorCount;
    const float* q;

    tca.select(i);

    if (!(mpu[i].readByte(MPU9250_ADDRESS, INT_STATUS) & 0x01))
      continue;  // data not ready yet, poll again on the next pass

    sampled = true;

    bool sendThis = (config.decimate <= 1) || (++sampleCount[i] >= config.decimate);
    if (sendThis) {
      sampleCount[i] = 0;
      beginBundle();
    }

    mpu[i].readBurstData(mpu[i].accelCount, mpu[i].gyroCount, &mpu[i].tempCount);  // Read accel, temp and gyro in one burst

    // Now we'll calculate the accleration value into actual g's
    // This depends on scale being set
    mpu[i].ax = (float)mpu[i].accelCount[0] * mpu[i].aRes - mpu[i].accelBias[0];
    mpu[i].ay = (float)mpu[i].accelCount[1] * mpu[i].aRes - mpu[i].accelBias[1];
    mpu[i].az = (float)mpu[i].accelCount[2] * mpu[i].aRes - mpu[i].accelBias[2];

    // Calculate the gyro value into actual degrees per second
    // This depends on scale being set
    mpu[i].gx = (float)mpu[i].gyroCount[0] * mpu[i].gRes - mpu[i].gyroBias[0];
    mpu[i].gy = (float)mpu[i].gyroCount[1] * mpu[i].gRes - mpu[i].gyroBias[1];
    mpu[i].gz = (float)mpu[i].gyroCount[2] * mpu[i].gRes - mpu[i].gyroBias[2];

    float xx, yy, zz;
    bool newMagData = readNewMagData(mpu[i], mpu[i].magCount);

    if (newMagData) {
      // Calculate the magnetometer values in milliGauss
      // Get actual magnetometer value, this depends on scale being set
      // Include factory calibration per data sheet and user environmental corrections
      mpu[i].mx = ((float)mpu[i].magCount[0] * mpu[i].mRes * mpu[i].factoryMagCalibration[0] - mpu[i].magBias[0]) * mpu[i].magScale[0];
      mpu[i].my = ((float)mpu[i].magCount[1] * mpu[i].mRes * mpu[i].factoryMagCalibration[1] - mpu[i].magBias[1]) * mpu[i].magScale[1];
      mpu[i].mz = ((float)mpu[i].magCount[2] * mpu[i].mRes * mpu[i].factoryMagCalibration[2] - mpu[i].magBias[2]) * mpu[i].magScale[2];

      // The IMU accelerometer and gyroscope use the axes printed on the MPU9250 silkscreen,
      // with +X and +Y in the plane of the board along the X and Y arrows and +Z pointing
      // upward out of the board (a right-handed frame).
      // The integrated AK8963 magnetometer has a different orientation: its +X points
      // along MPU9250 +Y, its +Y along MPU9250 +X, and its +Z opposite to MPU9250 +Z.
      // Remap the magnetometer to the MPU9250 frame so that a, g and m all use the
      // silkscreen axes (+Z upward).
      xx = mpu[i].mx;
      yy = mpu[i].my;
      zz = mpu[i].mz;
      mpu[i].mx = +yy;  // MPU9250 +X = AK8963 +Y
      mpu[i].my = +xx;  // MPU9250 +Y = AK8963 +X
      mpu[i].mz = -zz;  // MPU9250 +Z = AK8963 -Z
    }

    // Map from the MPU9250 PCB silkscreen coordinates to the Hammond 1551MINI enclosure coordinates, which is attached to one of the arms or legs. The body coordinate system is ALS (X=anterior, Y=left, Z=superior))
    // The connector/cable side is pointing in the superior direction (+Z), the indented lid is pointing in the anterior direction (+X), the Y-axis is pointing to the left.
    xx = mpu[i].ax;
    yy = mpu[i].ay;
    zz = mpu[i].az;
    mpu[i].ax = +zz;
    mpu[i].ay = -xx;
    mpu[i].az = -yy;

    xx = mpu[i].gx;
    yy = mpu[i].gy;
    zz = mpu[i].gz;
    mpu[i].gx = +zz;
    mpu[i].gy = -xx;
    mpu[i].gz = -yy;

    if (newMagData) {
      xx = mpu[i].mx;
      yy = mpu[i].my;
      zz = mpu[i].mz;
      mpu[i].mx = +zz;
      mpu[i].my = -xx;
      mpu[i].mz = -yy;
    }

    if (sendThis && config.raw) {
      // Output the raw values over OSC
      float values[3] = { mpu[i].ax, mpu[i].ay, mpu[i].az };
      appendOscMessage(oscAddress[i][OSC_A], values, 3);
      values[0] = mpu[i].gx;
      values[1] = mpu[i].gy;
      values[2] = mpu[i].gz;
      appendOscMessage(oscAddress[i][OSC_G], values, 3);
      if (newMagData) {
        values[0] = mpu[i].mx;
        values[1] = mpu[i].my;
        values[2] = mpu[i].mz;
        appendOscMessage(oscAddress[i][OSC_M], values, 3);
      }
    }

    if (newMagData && (config.ahrs || config.quaternion)) {
      // Must be called before updating quaternions!
      mpu[i].updateTime();

      // Rotate by 180 degrees about X to go from the ALS enclosure/body coordinate frame with +Z upward into a NED coordinate system (X=north, Y=east, Z=down).
      // The accelerometer is negated because it measures +1g upward specific force, whereas the filter expects gravity (+1g down).
      // Pass gyro rate as rad/s.
      ahrs[i].update(-mpu[i].ax, mpu[i].ay, mpu[i].az, mpu[i].gx * DEG_TO_RAD, -mpu[i].gy * DEG_TO_RAD, -mpu[i].gz * DEG_TO_RAD, mpu[i].mx, -mpu[i].my, -mpu[i].mz, mpu[i].deltat);

      // Get the four quaternion values
      q = ahrs[i].getQ();

      if (sendThis && config.quaternion) {
        // Output the quaternion values over OSC
        appendOscMessage(oscAddress[i][OSC_Q], q, 4);
      }

      if (config.ahrs) {
        // Define output variables from updated quaternion---these are Tait-Bryan
        // angles in the NED coordinate system of the filter, where the positive
        // z-axis is down toward Earth. Yaw is the angle between the x-axis and
        // Earth magnetic North (or true North if corrected for local declination);
        // looking down on the sensor, positive yaw is clockwise.
        // Pitch is angle between the x-axis and the Earth ground plane, toward the
        // Earth is positive, up toward the sky is negative. Roll is angle between
        // sensor y-axis and Earth ground plane, y-axis up is positive roll. These
        // arise from the definition of the homogeneous rotation matrix constructed
        // from quaternions. Tait-Bryan angles as well as Euler angles are
        // non-commutative; that is, the get the correct orientation the rotations
        // must be applied in the correct order which for this configuration is yaw,
        // pitch, and then roll.
        // For more see http://en.wikipedia.org/wiki/Conversion_between_quaternions_and_Euler_angles which has additional links.

        mpu[i].yaw = atan2(2.0f * (q[1] * q[2] + q[0] * q[3]), q[0] * q[0] + q[1] * q[1] - q[2] * q[2] - q[3] * q[3]);
        mpu[i].pitch = -asin(2.0f * (q[1] * q[3] - q[0] * q[2]));
        mpu[i].roll = atan2(2.0f * (q[0] * q[1] + q[2] * q[3]), q[0] * q[0] - q[1] * q[1] - q[2] * q[2] + q[3] * q[3]);
        mpu[i].yaw *= RAD_TO_DEG;
        mpu[i].pitch *= RAD_TO_DEG;
        mpu[i].roll *= RAD_TO_DEG;

        // The magnetic declination is the angle between magnetic north (the direction a compass needle points) and true north (geographic north along Earth's rotational axis).
        // See http://www.ngdc.noaa.gov/geomag-web/#declination
        // Declination of SparkFun Electronics (40°05'26.6"N 105°11'05.9"W) is 8° 30' E  ± 0° 21' (or 8.5°) on 2016-07-19
        // Declination in Nijmegen (51°50'31.7"N 5°51'34.0"E) is 1° 31' (or 1.5167°) on 2017-12-16
        mpu[i].yaw -= config.declination;

        // Output the AHRS values over OSC
        if (sendThis) {
          appendOscMessage(oscAddress[i][OSC_ROLL], mpu[i].roll);
          appendOscMessage(oscAddress[i][OSC_YAW], mpu[i].yaw);
          appendOscMessage(oscAddress[i][OSC_PITCH], mpu[i].pitch);
        }
      }
    }  // if ahrs or quaternion

    if (sendThis && config.temperature) {
      // Output the temperature over OSC
      mpu[i].temperature = ((float)mpu[i].tempCount) / 333.87 + 21.0;  // Temperature in degrees Centigrade
      appendOscMessage(oscAddress[i][OSC_TEMP], mpu[i].temperature);
    }

    // this section is in micros
    Now = micros();
    if (rateWindowStart[i] == 0)
      rateWindowStart[i] = Now;
    rateWindowCount[i]++;
    if ((Now - rateWindowStart[i]) >= 1000000UL) {
      sensorRate[i] = rateWindowCount[i] * (1000000.0f / (Now - rateWindowStart[i]));
      rateWindowCount[i] = 0;
      rateWindowStart[i] = Now;
      rate = sensorRate[i];
    }

    if (sendThis) {
      if (config.rate)
        appendOscMessage(oscAddress[i][OSC_RATE], sensorRate[i]);
      if (config.time)
        appendOscMessage(oscAddress[i][OSC_TIME], Now / 1000000.0f);

      Udp.beginPacket(outIp, config.port);
      Udp.write(txBuffer, txLength);
      Udp.endPacket();
    }

  }  // for each sensor

  startIndex++;
  if (startIndex >= sensorCount)
    startIndex = 0;

  // the previous section was in micros, the following section is in millis
  Now = millis();

  // Update the debug information once per second, independent of the data rate
  if ((debugLevel > 0) && (Now - lastDisplay) > 1000) {

    // blink green LED on and off every second
    if (digitalRead(LED_G)) {
      ledBlack();
    } else {
      ledGreen();
    }

    if (debugLevel > 1) {
      Serial.println("------------------------------------------------------------------------------");
      for (int i = 0; i < sensorCount; i++) {
        // Print acceleration values in milligs!
        Serial.print(oscPrefix[i]);
        Serial.print(" ax: ");
        Serial.print(1000 * mpu[i].ax);
        Serial.print(" mg ");
        Serial.print(", ay: ");
        Serial.print(1000 * mpu[i].ay);
        Serial.print(" mg ");
        Serial.print(", az: ");
        Serial.print(1000 * mpu[i].az);
        Serial.println(" mg ");

        // Print gyro values in degree/sec
        Serial.print(oscPrefix[i]);
        Serial.print(" gx: ");
        Serial.print(mpu[i].gx, 3);
        Serial.print(" degrees/sec ");
        Serial.print(", gy: ");
        Serial.print(mpu[i].gy, 3);
        Serial.print(" degrees/sec ");
        Serial.print(", gz: ");
        Serial.print(mpu[i].gz, 3);
        Serial.println(" degrees/sec");

        // Print mag values in milliGauss
        Serial.print(oscPrefix[i]);
        Serial.print(" mx: ");
        Serial.print(mpu[i].mx);
        Serial.print(" mG ");
        Serial.print(", my: ");
        Serial.print(mpu[i].my);
        Serial.print(" mG ");
        Serial.print(", mz: ");
        Serial.print(mpu[i].mz);
        Serial.println(" mG");

        if (config.ahrs) {
          // Print AHRS values in degrees
          Serial.print(oscPrefix[i]);
          Serial.print(" pitch: ");
          Serial.print(mpu[i].pitch, 2);
          Serial.print(", roll: ");
          Serial.print(mpu[i].roll, 2);
          Serial.print(", yaw: ");
          Serial.print(mpu[i].yaw, 2);
          Serial.println(" degrees");
        }  // if (config.ahrs)
      }
    }  // if debugLevel>1

    lastDisplay = millis();
  }  // if debugLevel>0

  if (!sampled) {
    // no sensor produced new data on this pass; let WiFi and background tasks run
    yield();
  }

#endif

}  // loop
