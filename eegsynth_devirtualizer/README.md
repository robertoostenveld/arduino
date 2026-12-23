# EEGSynth Devirtualizer

Arduino sketch that turns serial commands into analog CV and gate signals for modular/analog synthesizer control.

- Parses serial command messages to update CV and gate outputs.
- Uses SPI-driven MCP4822 DAC channels for voltage outputs and digital pins for gates.
- Designed as an EEGSynth hardware interface ("devirtualizer") between software and synth electronics.

Part of the EEGSynth ecosystem: https://www.eegsynth.org/
