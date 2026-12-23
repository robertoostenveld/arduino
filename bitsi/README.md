# BITSI - Bits to Serial Interface

Arduino Uno sketch that provides a USB/serial interface for button-box inputs and TTL trigger outputs.

- Reads 8 digital inputs and reports button state changes over serial.
- Writes 8 digital outputs as trigger pulses (or level changes) for EEG/MEG parallel/TTL input ports.
- Supports configuring the trigger pulse length via a simple serial programming sequence.

Based on the original DCCN lab BITSI implementation, with a cleaned-up firmware version in this repository.
