# ESP8266 Art-Net BCI Blinker

ESP8266 sketch that receives Art-Net DMX data and drives a NeoPixel/blink sequence for BCI stimulus/feedback use.

- Connects to WiFi (WiFiManager) and listens for Art-Net packets on a configured universe.
- Maps incoming DMX values to LED color/brightness and selectable blink sequences.
- Includes OTA/web server support for control and monitoring.
