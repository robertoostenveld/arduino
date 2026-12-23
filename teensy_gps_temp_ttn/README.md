# Teensy GPS/Temp TTN Node

Teensy + LMIC sketch for sending sensor payloads (GPS/temperature setup) to The Things Network (LoRaWAN).

- Uses LMIC for ABP/LoRaWAN communication and schedules periodic transmissions.
- Builds a payload from sensor readings for uplink messages.
- Requires private LoRaWAN keys/IDs in a local `secret.h` (not included).
