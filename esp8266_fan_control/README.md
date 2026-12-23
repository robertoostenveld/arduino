# ESP8266 PWM Fan Control

ESP8266 sketch for controlling and monitoring an ARCTIC BioniX F140 PWM fan.

- Generates a PWM signal to set fan speed.
- Uses an interrupt to count tachometer pulses and compute RPM.
- Prints speed/RPM information to the serial console.
