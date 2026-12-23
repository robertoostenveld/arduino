# ESP32 SDM120M Modbus Meter Reader

ESP32 (NodeMCU-32S) sketch for reading an SDM120-Modbus energy meter over RS485.

- Uses `ModbusMaster` on a hardware serial port to poll meter registers.
- Prints values such as voltage, current, active power, total energy, power factor, and frequency.
- Designed for an RS485 module with automatic direction control.
