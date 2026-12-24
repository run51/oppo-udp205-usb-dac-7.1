# dfu_slow.py: check the DAC, or write its firmware, when every other tool says "0 of N bytes"

## Check first: `--diag` (writes nothing)

    sudo python3 dfu_slow.py --diag

The DAC restarts in update mode, says what state it is in and sends back the first 64 bytes of its installed firmware, then
restarts normally. Playback is interrupted for a few seconds; the firmware is not changed. Look at the `UPLOAD` line:

- **64 bytes**: the installed firmware can read its flash chip (seen on our UDP-205);
- **0 bytes or an error**: it probably cannot. That is what we expect on a DAC that versions 3.40 to 3.42 can no longer
  update, probably because they support only one of the two flash chips OPPO's firmware knows. Not confirmed yet: please
  send us the text. In that case waiting longer (below) will most likely not help.

`--read FILE` reads the whole installed firmware back into a file (writes nothing to the DAC either).

## Write with long timeouts

**For one situation only.** The update of the OPPO UDP-205's USB DAC fails at once, with OPPO's tool or with the OPPO DAC 7.1 app,
at **"0 of N bytes transferred"** and the error `0xEE000003`, on any PC and with any firmware file (3.42, 3.40, OPPO's own 1.18).
A USB capture of such a DAC shows that it accepts the update mode, then does **not answer the first block of data within 5 seconds**,
which is all that Windows (and `dfu-util`) wait for. This script does what `dfu-util -D file -R` does but waits up to 60 seconds
(or more) for every request. If the DAC is only slow (probably its flash erase), the update then goes through. If it never
answers, the script says so, with the time it waited: that tells us the DAC itself is stuck.

If your update works, you do not need this.

## What is tested, what is not

Tested on one UDP-205 (`--diag`, `--read`, and writing 3.42 over itself, 131 072 bytes in 1.3 s) from a Raspberry Pi (Debian, Python 3.13,
libusb 1.0.5). Not tested on a DAC that fails like the above: that is what it is for. **macOS: not tested** (see below).
**Not for Windows** (it would need another driver for the DAC). Use it at your own risk: if a write stops halfway, the chip starts
OPPO's factory image, which is never erased, and you can try again.

## How

1. A Linux with Python 3 and libusb-1.0 (Ubuntu's "Try Ubuntu" live USB has both; Debian/Ubuntu: `sudo apt install libusb-1.0-0`).
2. The player **on**, on its **USB DAC input**, its USB DAC port connected to this computer. Nothing playing.
3. Get the script and the firmware (3.43: `oppo205_xmos_mch_0343.bin` of the [v3.43 release](https://github.com/run51/oppo-udp205-usb-dac-7.1/releases/tag/v3.43)).
4. Check that the DAC is seen (nothing is changed):

   ```
   sudo python3 dfu_slow.py --info
   ```

   It should print the DFU interface, the transfer size (64) and the attributes.
5. Write it:

   ```
   sudo python3 dfu_slow.py oppo205_xmos_mch_0343.bin --timeout 120
   ```

   It prints each slow step (the first block is the one that matters) and `done` at the end; the DAC then restarts by itself.
6. Whatever happens, **copy the text it prints** and send it to us: even a failure tells us how long the DAC took (or that it never answered).

## On a Mac (not tested)

The script has **not been tried on macOS**; the DAC's update interface has no driver there either, so it should work the same way.
Install libusb with [Homebrew](https://brew.sh) (`brew install libusb`; Python 3 comes with Apple's developer tools, or
`brew install python`), then follow the steps above from step 2. Start with `sudo python3 dfu_slow.py --info`, then `--diag`: neither writes anything.
If it cannot find the library or open the DAC, copy its message and send it to us.
