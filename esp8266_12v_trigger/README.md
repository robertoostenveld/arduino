# ESP8266 12V Trigger (NAD D3020)

ESP8266 sketch that exposes an HTTP-controlled 12V trigger for switching a NAD D3020 amplifier.

- Serves simple endpoints like `/on`, `/off`, `/status`, `/version`, and `/reset`.
- Drives a GPIO (via optocoupler) to provide a trigger signal to the amplifier.
- Uses WiFiManager for initial network setup and mDNS-friendly hosting.
