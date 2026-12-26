#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>

#if defined(ESP32)
#include <SPIFFS.h>
#endif

#ifndef ARDUINOJSON_VERSION
#error ArduinoJson version 7 not found, please include ArduinoJson.h in your .ino file
#endif

#if ARDUINOJSON_VERSION_MAJOR != 7
#error ArduinoJson version 7 is required
#endif

int var1, var2, var3;

bool loadConfig() {
  File configFile = SPIFFS.open("/config.json", "r");
  if (!configFile) {
    Serial.println("Failed to open config file for reading");
    return false;
  }

  size_t size = configFile.size();
  if (size > 1024) {
    Serial.println("Config file size is too large");
    return false;
  }

  std::unique_ptr<char[]> buf(new char[size]);
  configFile.readBytes(buf.get(), size);

  JsonDocument root;
  DeserializationError error = deserializeJson(root, buf.get());

  if (error) {
    Serial.print("Failed to parse config file: ");
    Serial.println(error.c_str());
    return false;
  }

  if (root["var1"].is<int>())
    var1 = root["var1"].as<int>();
  if (root["var2"].is<int>())
    var2 = root["var2"].as<int>();
  if (root["var3"].is<int>())
    var3 = root["var3"].as<int>();
  return true;
}

bool saveConfig() {
  JsonDocument root;
  root["var1"] = var1;
  root["var2"] = var2;
  root["var3"] = var3;

  File configFile = SPIFFS.open("/config.json", "w");
  if (!configFile) {
    Serial.println("Failed to open config file for writing");
    return false;
  }

  serializeJson(root, configFile);
  return true;
}

bool printConfig() {
  Serial.print("var1 = ");
  Serial.println(var1);
  Serial.print("var2 = ");
  Serial.println(var2);
  Serial.print("var3 = ");
  Serial.println(var3);
  return true;
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    ;
  }
  delay(1000);
  Serial.println("");
  Serial.println("setup start");

  if (SPIFFS.begin()) {
    Serial.println("SPIFFS ok");
  }
  else {
    Serial.println("SPIFFS fail");
  }
  
  if (loadConfig()) {
    Serial.println("loadConfig ok");
  }
  else {
    Serial.println("loadConfig fail");
  }
  
  if (printConfig()) {
      Serial.println("printConfig ok");
  }
  else {
    Serial.println("printConfig fail");
  }

  if (saveConfig()) {
    Serial.println("saveConfig ok");
  }
  else {
    Serial.println("loadConfig fail");
  }

  SPIFFS.end();
  Serial.println("setup end");
}

void loop() {
  delay(1000);
  Serial.print(".");
}
