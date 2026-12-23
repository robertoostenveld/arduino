# ESP32 INMP441 I2S Microphone

ESP32 sketch for reading audio from an INMP441 I2S microphone and streaming samples over the network.

- Configures I2S capture on an ESP32 (e.g., LOLIN32 Lite / NodeMCU-32S style boards).
- Collects microphone samples into UDP/TCP packets for remote processing or recording.
- Includes basic signal conditioning (running mean/scale) and network configuration options.
