# Teensy MIDI Filter/Bridge

Teensy sketch that forwards MIDI messages between hardware MIDI interfaces.

- Receives MIDI events on one serial MIDI interface and retransmits them on another.
- Includes handlers for common channel and system messages.
- Useful as a MIDI filter/bridge starting point (filter logic can be added in handlers).
