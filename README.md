# OPPO UDP-205 multichannel USB DAC firmware (XMOS XU216)

Replacement firmware for the XMOS XU216 of the OPPO UDP-205 stereo audio board (7UDP1605), built on XMOS's
open-source USB Audio library (lib_xua 5.2.0, sw_usb_audio v9.2.0). Goal: 8-channel PCM over USB to the player's
7.1 analog board. No MQA: OPPO's firmware 0118 (stereo + MQA) stays available through OPPO's DFU tool.

## Why a new firmware
The board is wired for the XMOS multichannel reference layout: USB on tile 1, all audio on tile 0, with the extra
I2S data lines on tile-0 ports 1E/1F/1G/1H (pins 62, 63, 64, 66). OPPO's firmware runs USB on tile 0 (its PHY then
takes 1E..1K) and the MQA decoder on tile 1, so only one data line (stereo) is usable there.

## Hardware map (measured 26/11/2026, see ../oppo-dv-mkv-tools/re/xmos/README.md)
| Signal | XU216 pin | Port (tile 0) | Goes to |
|---|---|---|---|
| MCLK in | 91 | 1L | U104 / oscillators (to confirm) |
| LRCK | 4 | 1N | U401-6 |
| BCLK | 5 | 1O | U401-3 (series R) |
| DATA0 | 3 | 1M | U401-10 |
| line | 62 | 1E | U402-3 |
| line | 63 | 1F | U402-6 |
| line | 64 | 1G | U402-10 |
| line | 66 | 1H | U402-13 |
U401/U402 (SN74LVC257A) select MT8581 (A) or XMOS (B), switched by the player (GPIO 22). Three of 1E-1H are
DATA1-3, one is DSD3: a tone test will tell which.

## Still open
- MCLK reaches tile 0 only (pin 91 <-> pin 13 open, measured in ohms 27/11): lib_xua is changed
  (patches/lib_xua-5.2.0-mclk-count-on-audio-tile.patch, option XUA_MCLK_COUNT_ON_AUDIO_TILE): a tile-0 task
  timestamps a port clocked by the audio MCLK clock block (16B, like OPPO's counter) and answers the USB tile's
  buffering task once per SOF over a channel.
- I2C to the player (slave 0x3C): probably tile-1 1C/1D (pins 121/122, from OPPO's firmware), not confirmed.
- Interrupt line to the player's GPIO 24: XMOS pin 100 = tile-0 port 4F bit 3, through U408 (TI dual buffer) - so it
  must be driven from tile 0, and the other 4F bits (pins 96, 98, 99) must keep OPPO's levels (meaning unknown).
- 44.1/48 kHz family MCLK selection (U104 and two oscillators; 4E/4F GPIO in OPPO's firmware?).
- SPI flash part number (U105) for xflash.
- Player side: the driver mutes channels 3-8 of the 7.1 DAC for the XMOS source (ES9038_Set_Volume_MCH): kernel
  patch, enabled only when the XMOS reports version 0x02xx.

## Build
    ./sandbox_setup.sh        # once: XMOS libraries + our lib_xua change in ./sandbox
    cd ~/xmos/XTC/XMOS/XTC/15.3.1 && source ./SetEnv && export PATH=~/xmos/venv/bin:$PATH
    cd app_oppo205_mch && cmake -G Ninja -B build && ninja -C build
    xflash --factory-version 14.3 --upgrade 1 bin/app_oppo205_mch.xe -o out/upgrade.bin
The upgrade image has the same header as OPPO's (magic 0x00ff51de, header 0x40, version 1, 2 tiles, bit-reversed).
The factory tools version (14.3 here) is a guess: to check against the factory image before any flashing.

## Safety rule
Nothing is flashed before: MCLK routing settled, I2C pins confirmed and a recovery path in the firmware (a player
I2C command that erases the upgrade image so the factory firmware boots again), and the user's explicit go.
