# Teensy TTN Example 1

Basic Teensy + LMIC LoRaWAN example for sending periodic messages to The Things Network.

- Sends a fixed payload on a timed schedule using LMIC.
- Handles LMIC events and schedules the next uplink after TX completion.
- Requires private TTN credentials in `secret.h`.
