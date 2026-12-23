# ESP8266 P1 Smart Meter to ThingSpeak

ESP8266 (Wemos D1 mini PRO) sketch for reading Dutch smart meter P1 telegrams and publishing data to ThingSpeak.

- Uses SoftwareSerial and the `dsmr` library to parse P1 port data from an ISKRA AM500 meter.
- Publishes measurements via MQTT or HTTP (depending on compile-time options).
- Designed for low-power P1-port-powered setups (with LiPo buffer).
