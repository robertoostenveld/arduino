# Teensy TTN Example 2

Teensy + LMIC LoRaWAN sketch with sensor/button/LED integration for TTN communication.

- Periodically reads sensors (e.g., temperature via OneWire/Dallas) and transmits data.
- Handles incoming downlink data and local button/LED interactions.
- Requires private TTN credentials in `secret.h`.
