# EEGSynth CV/Gate (MCP4822)

Arduino Nano sketch for an EEGSynth-compatible CV/gate interface using MCP4822 12-bit DACs.

- Receives simple serial commands (e.g. `*c1v1024#`, `*g1v1#`) to set control voltages and gate states.
- Drives multiple DAC channels for CV outputs and digital pins for gate outputs.
- Intended for bridging computer-controlled signals to analog synthesizer hardware.

Part of the EEGSynth ecosystem: https://www.eegsynth.org/
