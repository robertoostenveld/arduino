# Blender Defender

Arduino sketch for a motion-triggered "defender" build using a PIR sensor, button, status LEDs, and a KlikAanKlikUit (KAKU) RF switch.

- Arms/disarms via a push button with debounce handling.
- Uses a PIR sensor to detect motion when armed.
- Controls a remote power switch via JeeLib/KAKU commands and shows state on red/green LEDs.
- Includes optional serial debug output.
