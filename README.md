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

## Board facts read on the components (27/11)
- X101 = 12.000 MHz crystal (the XMOS reference board uses 24 MHz): oppo205.xn says 12MHz for both nodes.
- MCLK oscillators XU2 45.158 MHz, XO3 49.152 MHz; boot flash U105 cFeon EN25F40.

## Still open
- MCLK reaches tile 0 only (pin 91 <-> pin 13 open, measured in ohms 27/11): lib_xua is changed
  (patches/lib_xua-5.2.0-oppo.patch, option XUA_MCLK_COUNT_ON_AUDIO_TILE): a tile-0 task
  timestamps a port clocked by the audio MCLK clock block (16B, like OPPO's counter) and answers the USB tile's
  buffering task once per SOF over a channel.
- I2C to the player (slave 0x3C): probably tile-1 1C/1D (pins 121/122, from OPPO's firmware), not confirmed.
- Interrupt line to the player's GPIO 24: XMOS pin 100 = tile-0 port 4F bit 3, through U408 (TI dual buffer) - so it
  must be driven from tile 0, and the other 4F bits (pins 96, 98, 99) must keep OPPO's levels (meaning unknown).
- 44.1/48 kHz family MCLK selection: oscillators XU2 45.158 MHz and XO3 49.152 MHz (1024 fs, read 27/11) next to
  U104 (6-pin, same "SYP"-type marking as U408): which XMOS pin selects them is to measure (probably 93-99, 4E/4F).
- Boot flash U105 = cFeon EN25F40 (4 Mbit, JEDEC 0x1C3113): described as DFU_FLASH_DEVICE with OPPO's own
  parameters (64 KB sectors, 0xD8 erase, fast read 0x0B).
- Player side: the driver mutes channels 3-8 of the 7.1 DAC for the XMOS source (ES9038_Set_Volume_MCH): kernel
  patch, enabled only when the XMOS reports version 0x02xx.

## Build
    ./sandbox_setup.sh        # once: XMOS libraries + our lib_xua change in ./sandbox
    cd ~/xmos/XTC/XMOS/XTC/15.3.1 && source ./SetEnv && export PATH=~/xmos/venv/bin:$PATH
    cd app_oppo205_mch && cmake -G Ninja -B build && ninja -C build
    xflash --factory-version 14.3 --upgrade 1 bin/app_oppo205_mch.xe -o out/upgrade.bin
The upgrade image has the same header as OPPO's (magic 0x00ff51de, header 0x40, version 1, 2 tiles, bit-reversed).
The factory tools version (14.3 here) is a guess: to check against the factory image before any flashing.

## Safety (27/11)
Our lib_xua changes (patches/lib_xua-5.2.0-oppo.patch), all behind options set in xua_conf.h:
- XUA_MCLK_COUNT_ON_AUDIO_TILE: feedback MCLK timestamps from tile 0.
- XUA_DFU_STANDALONE: the DFU (flash) handler runs as its own task on tile 0 and endpoint 0 no longer stops the
  audio (with a handshake) before DFU: DFU works even if the audio path is stuck.
- XUA_MCLK_FALLBACK_REF: if MCLK does not toggle when the I2S ports are set up, BCLK runs from the 100 MHz
  reference instead of blocking (checked in xsim: with 1L idle, BCLK on 1O keeps running).
- g_xua_usb_reset_count in endpoint 0 (bus resets seen).
Ways back to OPPO's factory firmware (all erase our upgrade image, then reboot):
1. The DFU tool's "revert to factory" request (lib_xua, XMOS_DFU_REVERTFACTORY).
2. USB watchdog: a host resets the bus but never configures us for 5 minutes after power-up (OPPO_USB_WATCHDOG_S).
3. The player's I2C: write 0xA5 then 0x5A to register 0x1F of 0x3C (needs the I2C pins to be right).
Bus-powered declaration like OPPO's (no dependence on the VBUS pin).
- With XUA_DFU_STANDALONE the flash library gets its own clock block (5): block 3 is the I2S bit clock, which keeps
  running during DFU (checked in the image: p_flash ends with 0x506).
- Tile 1: the supervisor (report, watchdog, revert requests, stream format) runs apart from the I2C slave, which
  waits for SDA high before anything else: a wrong I2C pin guess cannot stall the safety features.

## Diagnostic firmware (27/11, build config "diag", image out/oppo205_diag_upgrade.bin)
Stereo only, on OPPO's own lines (1M DATA0, 1N LRCK, 1O BCLK): electrically what firmware 0118 does, plus:
1. Pin survey, nothing driven (oppo_pins.c): 4E0-3, 4F0-3, 1P, 1E-1H (tile 0) and 1C/1D (tile 1) are read as
   inputs with the weak pull-down, then the weak pull-up. 'f' = follows both (driven by nobody), 'H'/'L' = held
   by another chip or a resistor, '~' = a live signal. Why: OPPO's firmware has 4E/4F set/clear helpers
   (0x40124 -> 4F, 0x4016a -> 4E) but no caller was found, so these pins may not be outputs on this board.
2. MCLK: frequency on 1L at rest, with the weak pull-up on all of 4E, 4F, 1P, then with each 'f' pin driven high
   alone (drive-high mode: the other pins of the port stay undriven). A pin held by another chip is never driven.
   No clock at all: retried for about a minute (the player may start the oscillators with its USB DAC input).
3. I2C slave started only if 1C/1D look like an I2C bus ('H' or '~').
4. Report as the USB product name (<60 characters, lib_xud's string buffer is 120 bytes of UTF-16), e.g.
   "OPPO ffff ffff f ffff|45|444|4944 4444 4|E1>9 I2C HH": pins 4E0-3 4F0-3 1P 1E-1H | MCLK at rest (MHz) | weak
   pull-up 4E 4F 1P | each free pin high (4E0-3 4F0-3 1P; 4 = 45.1584 family, 9 = 49.152, - none, ? other,
   x not tested) | select found | I2C pins. The USB attach waits for it (75 s at most).
5. Goes back to the factory firmware by itself if no host configured it within 5 minutes of power-up.
Nothing is driven for MCLK select or the interrupt after the survey. Do not play audio with it.

## Safety rule
Nothing is flashed before: MCLK routing settled, I2C pins confirmed and a recovery path in the firmware (a player
I2C command that erases the upgrade image so the factory firmware boots again), and the user's explicit go.

## Results on the board (27/11)
- Diagnostic 0200: our firmware boots, USB enumerates, OPPO's DFU tool sees it. Pins: 4E2 (pin 95), 4F3 (pin 100) and
  1P (pin 7) held high, the rest low (the internal pull-up does not seem to act on inputs: 'L' is not conclusive);
  1C/1D held high (I2C pull-ups). MCLK 45.1584 MHz at rest.
- Diagnostic 0201: 1P driven low for 300 ms -> the player read our registers (rate code 5, MQA code 0x0A, in its
  kernel log via vidinfo): **1P = interrupt line (player GPIO 24, active low), 1C/1D = I2C, confirmed**. MCLK unchanged.
- DFU from our firmware 0200 failed at block 0: lib_xua's FLASH_MAX_UPGRADE_SIZE default (512 KB) is the whole
  EN25F40, so fl_startImageAdd had no room, which dfu.xc took for "still erasing" (endless DNBUSY). Our image was
  already erased: the factory image (OPPO 1.12) booted. Fixed in 0202 (128 KB, blocking erase, error on no room):
  0202 -> 0118 through OPPO's tool succeeded (105216 bytes).
- Flash layout (0202): boot loader 0-0x9F0, factory OPPO 1.12 at 0x9F0 (0x6994 bytes), upgrade image at 0x10000.
- MCLK watch (0202), playback from a PC at 44.1 then 48 kHz: MCLK stays 45 MHz; neither the player nor its driver
  switch it. The 48 kHz select is still to be found (reference board: GPIO port 8C bit 7, X0D33).
