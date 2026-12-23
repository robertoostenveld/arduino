# ESP8266 FieldTrip Buffer Client

ESP8266 sketch that connects to WiFi and streams sample data to a FieldTrip buffer server.

- Opens a TCP connection to a FieldTrip buffer (`FTHOST`/`FTPORT`).
- Writes a header and periodically pushes data blocks.
- Serves as a simple template for ESP8266-to-FieldTrip data streaming.
