# RP2040 DAC7578 MEG Phantom Driver

Adafruit Feather RP2040 sketch for driving up to three DAC7578 boards (24 channels total) to generate sine-wave currents.

- Intended for MEG phantom setups (OPM/SQUID) using controlled dipole source signals.
- Generates per-channel sine waves with configurable frequency/phase settings.
- Auto-detects connected DAC boards at startup over I2C.
