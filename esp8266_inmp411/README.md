# ESP8266 INMP411 I2S Microphone

ESP8266 (Wemos D1 mini class) sketch for reading an INMP411 I2S microphone and sending samples over WiFi.

- Configures I2S RX on ESP8266 and captures microphone samples.
- Applies simple DC offset removal with a running mean.
- Buffers samples into packets for TCP/UDP transmission to a host.
