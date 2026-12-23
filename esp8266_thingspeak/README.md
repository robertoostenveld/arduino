# ESP8266 ThingSpeak RSSI Logger

Simple ESP8266 sketch that posts WiFi signal strength (RSSI) to a ThingSpeak channel.

- Connects to WiFi using credentials from `secret.h`.
- Periodically sends an HTTP POST update to `api.thingspeak.com`.
- Useful as a minimal connectivity/telemetry test sketch.
