# Overview

This is an Arduino sketch for an ESP8266 module that is connected to a number of inertial motion units (IMUs). It sends the data from the IMUs over OSC to a computer.

See <https://robertoostenveld.nl/motion-capture-system/> for more details.

## SPIFFS for static files

You should not only write the firmware to the ESP8266 module, but also the static content for the web interface. The html, css and javascript files located in the data directory should be written to the SPIFS filesystem on the ESP8266. See for example <https://esp8266.github.io/Arduino/versions/2.0.0/doc/filesystem.html> and <https://www.instructables.com/id/Using-ESP8266-SPIFFS> for instructions.

You will get a "file not found" error if the firmware cannot access the data files.

The Arduino IDE version 1.8.x included in the menu an option to write data to the SPIFFS filesystem, but the Arduino IDE version 2.3.x does not. Using version 2.3.x you can use the following on the command line:

```
# Build SPIFFS image from ./data
~/Library/Arduino15/packages/esp8266/tools/mkspiffs/3.1.0-gcc10.3-e5f9fec/mkspiffs -c ./data -p 256 -b 8192 -s 0x1FA000 /tmp/esp8266_imu_osc.spiffs.bin

# Upload (close Serial Monitor first)
~/Library/Arduino15/packages/esp8266/tools/python3/3.7.2-post1/python3 ~/Library/Arduino15/packages/esp8266/hardware/esp8266/3.1.2/tools/upload.py --chip esp8266 --port /dev/cu.usbserial-3120 --baud 921600 --before default_reset --after hard_reset write_flash 0x200000 /tmp/esp8266_imu_osc.spiffs.bin
```
