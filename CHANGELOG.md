# Changelog

## v3.40

First public release (the code validated as 3.36 on 28 November 2026).

- USB formats: PCM 7.1 32-bit up to 192 kHz, PCM stereo 32-bit up to 768 kHz, PCM 5.1 24-bit up to 384 kHz, native
  DSD stereo up to DSD512, native DSD 5.1 up to DSD128 (also through an 8-channel raw format, for OPPO's Windows
  driver), DoP.
- Every channel on the 7.1 analog outputs; front left/right also on the stereo XLR/RCA outputs.
- Board switches set as OPPO's firmware does; internal player, coaxial and optical inputs unchanged.
- Finds the USB input by itself after an update.
- Safety nets back to the factory image (USB watchdog, player I2C command); OPPO's 0118 can be reflashed any time.
- USB product name: OPPO UDP-205 USB DAC 7.1.
