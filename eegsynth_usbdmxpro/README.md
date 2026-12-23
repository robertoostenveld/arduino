# EEGSynth USB-DMX Pro

Arduino sketch that implements a USB-to-DMX512 bridge (Enttec DMX USB Pro-like protocol subset).

- Receives DMX packets over USB serial and outputs DMX512 via `DmxSimple`.
- Intended for controlling DMX lighting from computer software.
- Targets an Arduino Nano/compatible 5V board with a MAX485 interface to a DMX XLR connector.
