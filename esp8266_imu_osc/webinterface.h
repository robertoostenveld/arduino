#ifndef _WEBINTERFACE_H_
#define _WEBINTERFACE_H_

#include <Arduino.h>
#include <ArduinoJson.h>
#include <string.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <FS.h>

#ifndef ARDUINOJSON_VERSION
#error ArduinoJson version 7 not found, please install ArduinoJson 7.x
#endif

#if ARDUINOJSON_VERSION_MAJOR != 7
#error ArduinoJson version 7 is required
#endif

#define MAX_SENSORS 8

/* these are for integer numbers */
#define N_JSON_TO_CONFIG(x, y) { if (root[y].is<int>()) { config.x = root[y].as<int>(); } }
#define N_CONFIG_TO_JSON(x, y) { root[y] = config.x; }
#define N_KEYVAL_TO_CONFIG(x, y) { if (server.hasArg(y)) { String str = server.arg(y); config.x = str.toFloat(); } }

/* these are for floating point numbers */
#define F_JSON_TO_CONFIG(x, y) { if (root[y].is<float>()) { config.x = root[y].as<float>(); } }
#define F_CONFIG_TO_JSON(x, y) { root[y] = config.x; }
#define F_KEYVAL_TO_CONFIG(x, y) { if (server.hasArg(y)) { String str = server.arg(y); config.x = str.toFloat(); } }

/* these are for strings */
#define S_JSON_TO_CONFIG(x, y) { if (root[y].is<const char *>()) { strncpy(config.x, root[y].as<const char *>(), sizeof(config.x) - 1); config.x[sizeof(config.x) - 1] = '\0'; } }
#define S_CONFIG_TO_JSON(x, y) { root[y] = config.x; }
#define S_KEYVAL_TO_CONFIG(x, y) { if (server.hasArg(y)) { String str = server.arg(y); strncpy(config.x, str.c_str(), sizeof(config.x) - 1); config.x[sizeof(config.x) - 1] = '\0'; } }

struct Config {
  int sensors;
  int decimate;
  int raw;
  int ahrs;
  int quaternion;
  int temperature;
  int rate;
  int time;
  float declination;
  char destination[32];
  int port;
};

extern Config config;

bool defaultConfig(void);
bool loadConfig(void);
bool saveConfig(void);
void validateConfig(void);
void parseDestination(void);

void handleUpdate1(void);
void handleUpdate2(void);
void handleDirList(void);
void handleNotFound(void);
void handleRedirect(String);
void handleRedirect(const char *);
bool handleStaticFile(String);
bool handleStaticFile(const char *);
void handleJSON();
void handleFileUpload();  // https://tttapa.github.io/ESP8266/Chap12%20-%20Uploading%20to%20Server.html

#endif
