#!/usr/bin/env python3
"""
dfu_slow.py - writes a firmware to the OPPO UDP-205 USB DAC (VID 22d9, PID 0461) over USB DFU, like `dfu-util -D file -R`,
but every USB control transfer may take a long time (default 60 s instead of the usual 5 s). For a DAC whose update
loader needs more than 5 s for its first block (the flash erase) and so fails with "0 of N bytes" in every other tool.

Needs only Python 3 and libusb-1.0 (the library dfu-util itself uses). Run as root:
    sudo python3 dfu_slow.py firmware.bin                 write it
    sudo python3 dfu_slow.py --info                       only show the DFU interface of the DAC, change nothing
    sudo python3 dfu_slow.py firmware.bin --timeout 120   wait up to 120 s per request
    sudo python3 dfu_slow.py --diag                       ask the DAC for its state and read the start of its firmware (writes nothing)
    sudo python3 dfu_slow.py --read installed.bin         read the installed firmware back (writes nothing)

The DAC must be on (the player on, on its USB DAC input). Nothing else may use it: stop playback first.
If a write stops halfway, the chip starts OPPO's factory image (never erased): try again.
"""
import argparse, ctypes, ctypes.util, struct, sys, time

VID, PID = 0x22D9, 0x0461
DFU_DETACH, DFU_DNLOAD, DFU_UPLOAD, DFU_GETSTATUS, DFU_CLRSTATUS, DFU_GETSTATE, DFU_ABORT = 0, 1, 2, 3, 4, 5, 6
ST = {0: 'appIDLE', 1: 'appDETACH', 2: 'dfuIDLE', 3: 'dfuDNLOAD-SYNC', 4: 'dfuDNBUSY', 5: 'dfuDNLOAD-IDLE',
      6: 'dfuMANIFEST-SYNC', 7: 'dfuMANIFEST', 8: 'dfuMANIFEST-WAIT-RESET', 9: 'dfuUPLOAD-IDLE', 10: 'dfuERROR'}


def say(msg):
    print('%s  %s' % (time.strftime('%H:%M:%S'), msg), flush=True)


class Usb:
    def __init__(self):
        names = [ctypes.util.find_library('usb-1.0'), 'libusb-1.0.so.0', 'libusb-1.0.dylib',
                 '/usr/local/lib/libusb-1.0.dylib', '/opt/homebrew/lib/libusb-1.0.dylib']
        self.l = None
        for name in names:
            if not name:
                continue
            try:
                self.l = ctypes.CDLL(name)
                break
            except OSError:
                pass
        if self.l is None:
            sys.exit('libusb-1.0 not found (Debian/Ubuntu: sudo apt install libusb-1.0-0; macOS with Homebrew: brew install libusb)')
        l = self.l
        l.libusb_open_device_with_vid_pid.restype = ctypes.c_void_p
        l.libusb_open_device_with_vid_pid.argtypes = [ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint16]
        l.libusb_close.argtypes = [ctypes.c_void_p]
        l.libusb_claim_interface.argtypes = [ctypes.c_void_p, ctypes.c_int]
        l.libusb_release_interface.argtypes = [ctypes.c_void_p, ctypes.c_int]
        l.libusb_set_interface_alt_setting.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
        l.libusb_reset_device.argtypes = [ctypes.c_void_p]
        l.libusb_control_transfer.argtypes = [ctypes.c_void_p, ctypes.c_uint8, ctypes.c_uint8, ctypes.c_uint16,
                                              ctypes.c_uint16, ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint]
        l.libusb_strerror.restype = ctypes.c_char_p
        self.ctx = ctypes.c_void_p()
        if l.libusb_init(ctypes.byref(self.ctx)) != 0:
            sys.exit('libusb_init failed')

    def err(self, code):
        return '%s (%d)' % (self.l.libusb_strerror(code).decode(), code)

    def open(self):
        return self.l.libusb_open_device_with_vid_pid(self.ctx, VID, PID)

    def ctl(self, h, bm, br, wv, wi, data=b'', wlen=0, timeout=5000):
        """OUT: data is sent. IN: wlen bytes are read. Returns (rc, bytes)."""
        if bm & 0x80:
            buf = ctypes.create_string_buffer(wlen)
            rc = self.l.libusb_control_transfer(h, bm, br, wv, wi, buf, wlen, timeout)
            return rc, buf.raw[:rc] if rc > 0 else b''
        buf = ctypes.create_string_buffer(bytes(data), max(len(data), 1))
        rc = self.l.libusb_control_transfer(h, bm, br, wv, wi, buf, len(data), timeout)
        return rc, b''


def parse_config(cfg):
    """DFU interfaces of a configuration descriptor: list of dict(num, alt, proto, attrs, detach_ms, xfer)."""
    out, pos, cur = [], 0, None
    while pos + 2 <= len(cfg):
        ln, typ = cfg[pos], cfg[pos + 1]
        if ln < 2:
            break
        d = cfg[pos:pos + ln]
        if typ == 4 and len(d) >= 9:
            cur = None
            if d[5] == 0xFE and d[6] == 1:
                cur = dict(num=d[2], alt=d[3], proto=d[7], attrs=0, detach_ms=0, xfer=64)
                out.append(cur)
        elif typ == 0x21 and cur is not None and len(d) >= 7:
            cur['attrs'], cur['detach_ms'], cur['xfer'] = d[2], d[3] | d[4] << 8, d[5] | d[6] << 8
        pos += ln
    return out


def read_config(u, h):
    rc, head = u.ctl(h, 0x80, 6, 0x0200, 0, wlen=9, timeout=5000)
    if rc < 9:
        return []
    total = head[2] | head[3] << 8
    rc, cfg = u.ctl(h, 0x80, 6, 0x0200, 0, wlen=total, timeout=5000)
    return parse_config(cfg) if rc > 0 else []


def get_status(u, h, iface, timeout):
    t = time.time()
    rc, d = u.ctl(h, 0xA1, DFU_GETSTATUS, 0, iface, wlen=6, timeout=timeout)
    if rc < 6:
        raise RuntimeError('GETSTATUS failed: %s after %.1f s' % (u.err(rc), time.time() - t))
    return d[0], d[4], (d[1] | d[2] << 8 | d[3] << 16)      # bStatus, bState, bwPollTimeout (ms)


def find_dfu(u, want_proto, wait_s):
    """Open the DAC until its DFU interface of the wanted protocol (1 runtime, 2 DFU mode) shows up."""
    end = time.time() + wait_s
    while True:
        h = u.open()
        if h:
            ifs = [i for i in read_config(u, h) if i['proto'] == want_proto]
            if ifs:
                return h, ifs[0]
            u.l.libusb_close(h)
        if time.time() > end:
            return None, None
        time.sleep(0.3)


def diagnose(u, h, iface, xfer):
    """What the DAC says about itself (nothing is written): state and status, then the first block of its installed image."""
    say('DIAGNOSTIC: asking the DAC for its state (5 s per request)...')
    try:
        bstatus, state, poll = get_status(u, h, iface, 5000)
        say('DIAGNOSTIC: GETSTATUS: status %d, state %s, poll timeout %d ms' % (bstatus, ST.get(state, state), poll))
    except RuntimeError as e:
        say('DIAGNOSTIC: GETSTATUS: %s' % e)
    rc, d = u.ctl(h, 0xA1, DFU_GETSTATE, 0, iface, wlen=1, timeout=5000)
    say('DIAGNOSTIC: GETSTATE: %s' % (('state %s' % ST.get(d[0], d[0])) if rc >= 1 else u.err(rc) if rc < 0 else 'empty answer'))
    rc, blk = u.ctl(h, 0xA1, DFU_UPLOAD, 0, iface, wlen=xfer, timeout=5000)
    if rc < 0:
        say('DIAGNOSTIC: UPLOAD of block 0 (reading the installed firmware): %s' % u.err(rc))
    else:
        say('DIAGNOSTIC: UPLOAD of block 0: %d bytes, first 32: %s' % (rc, bytes(blk[:32]).hex()))


def leave_dfu(u, h, iface):
    """Back to normal without writing: in DFU mode a detach request restarts the DAC on its installed firmware."""
    u.ctl(h, 0x21, DFU_ABORT, 0, iface, timeout=5000)
    u.ctl(h, 0x21, DFU_DETACH, 1000, iface, timeout=5000)
    u.l.libusb_reset_device(h)
    u.l.libusb_close(h)
    h, d = find_dfu(u, 1, 10)
    if h is None:
        say('the DAC is still in DFU mode: switch the player off and on')
    else:
        u.l.libusb_close(h)
        say('done: nothing was written, the DAC is back to normal')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('file', nargs='?', help='the firmware (.bin) to write')
    ap.add_argument('--info', action='store_true', help='only show the DFU interface, change nothing')
    ap.add_argument('--read', metavar='FILE', help='read the firmware installed in the DAC back into FILE (changes nothing)')
    ap.add_argument('--diag', action='store_true', help='ask the DAC for its state and read the first block of its firmware (changes nothing)')
    ap.add_argument('--timeout', type=int, default=60, help='seconds allowed for each USB request (default 60)')
    a = ap.parse_args()
    if not a.info and not a.file and not a.read and not a.diag:
        ap.error('give the firmware file, or --info, or --read FILE, or --diag')
    T = a.timeout * 1000
    u = Usb()
    h, d = find_dfu(u, 1, 0)
    mode = 'runtime'
    if h is None:
        h, d = find_dfu(u, 2, 0)
        mode = 'DFU mode'
    if h is None:
        sys.exit('no OPPO USB DAC (22d9:0461) with a DFU interface found: is the player on, on its USB DAC input? run as root?')
    say('DAC found in %s: DFU interface %d (alt %d), transfer size %d, detach timeout %d ms, attributes 0x%02x' %
        (mode, d['num'], d['alt'], d['xfer'], d['detach_ms'], d['attrs']))
    if a.info:
        u.l.libusb_close(h)
        return
    reading = bool(a.read)
    data = b'' if (reading or a.diag) else open(a.file, 'rb').read()
    if a.diag:
        say('diagnostic only: nothing is written')
    elif reading:
        say('reading back the firmware installed in the DAC into %s (nothing is changed); every USB request may take up to %d s' % (a.read, a.timeout))
    if not a.diag and not reading:
        say('firmware: %s, %d bytes; every USB request may take up to %d s' % (a.file, len(data), a.timeout))
    iface = d['num']
    if mode == 'runtime':
        if u.l.libusb_claim_interface(h, iface) != 0:
            sys.exit('cannot claim the DFU interface (is another program using the DAC?)')
        rc, _ = u.ctl(h, 0x21, DFU_DETACH, 1000, iface, timeout=5000)
        say('DFU_DETACH sent: %s' % ('ok' if rc >= 0 else u.err(rc)))
        if rc < 0:
            sys.exit('the DAC refused the detach request')
        if not d['attrs'] & 0x08:                          # the device does not detach by itself: USB reset
            u.l.libusb_reset_device(h)
        u.l.libusb_close(h)
        say('waiting for the DAC to come back in DFU mode...')
        h, d = find_dfu(u, 2, 6)
        if h is None:                                      # some firmwares want the XMOS request (0xF2, "reset into DFU") instead
            say('no DFU mode after DFU_DETACH: trying the XMOS request RESETINTODFU (0xF2)')
            h2, d2 = find_dfu(u, 1, 4)
            if h2 is not None:
                u.l.libusb_claim_interface(h2, d2['num'])
                rc, _ = u.ctl(h2, 0x21, 0xF2, 0, d2['num'], timeout=5000)
                say('RESETINTODFU: %s' % ('ok' if rc >= 0 else u.err(rc)))
                u.l.libusb_close(h2)
            h, d = find_dfu(u, 2, 15)
        if h is None:
            sys.exit('the DAC did not come back in DFU mode within 25 s')
        say('DFU mode: interface %d, transfer size %d' % (d['num'], d['xfer']))
        iface = d['num']
    if u.l.libusb_claim_interface(h, iface) != 0:
        sys.exit('cannot claim the DFU interface in DFU mode')
    u.l.libusb_set_interface_alt_setting(h, iface, d['alt'])
    bstatus, state, poll = get_status(u, h, iface, 5000)
    say('state %s, status %d' % (ST.get(state, state), bstatus))
    if state == 10:
        u.ctl(h, 0x21, DFU_CLRSTATUS, 0, iface, timeout=5000)
        bstatus, state, poll = get_status(u, h, iface, 5000)
    if state not in (2,):
        u.ctl(h, 0x21, DFU_ABORT, 0, iface, timeout=5000)
        bstatus, state, poll = get_status(u, h, iface, 5000)
    if state != 2:
        sys.exit('the DAC is not in dfuIDLE (state %s): power-cycle the player and try again' % ST.get(state, state))
    if a.diag:
        diagnose(u, h, iface, d['xfer'])
        leave_dfu(u, h, iface)
        return
    if reading:
        import hashlib
        out, n, t0, slow = bytearray(), 0, time.time(), []
        while True:
            t = time.time()
            rc, blk = u.ctl(h, 0xA1, DFU_UPLOAD, n, iface, wlen=d['xfer'], timeout=T)
            took = time.time() - t
            if took > 0.5:
                slow.append((n, took)); say('block %d took %.2f s' % (n, took))
            if rc < 0:
                sys.exit('read of block %d failed: %s after %.1f s (%d bytes read so far)' % (n, u.err(rc), took, len(out)))
            out += blk; n += 1
            if rc < d['xfer']:
                break
        open(a.read, 'wb').write(bytes(out))
        say('first 32 bytes: %s' % bytes(out[:32]).hex())
        say('read %d bytes in %.1f s (%d blocks); md5 %s; slow blocks: %s' % (len(out), time.time() - t0, n, hashlib.md5(out).hexdigest(), slow or 'none'))
        leave_dfu(u, h, iface)
        return
    xfer, n, off, t0 = d['xfer'], 0, 0, time.time()
    slow = []
    while off < len(data):
        chunk = data[off:off + xfer]
        t = time.time()
        rc, _ = u.ctl(h, 0x21, DFU_DNLOAD, n, iface, data=chunk, timeout=T)
        took = time.time() - t
        if rc < 0:
            diagnose(u, h, iface, xfer)
            sys.exit('block %d (%d of %d bytes): the DAC did not accept it: %s after %.1f s' % (n, off, len(data), u.err(rc), took))
        t = time.time()
        bstatus, state, poll = get_status(u, h, iface, T)
        while state == 4:                                  # dfuDNBUSY: the DAC is still writing / erasing
            time.sleep(max(poll, 1) / 1000.0)
            bstatus, state, poll = get_status(u, h, iface, T)
        total = took + (time.time() - t)
        if total > 0.5:
            slow.append((n, total))
            say('block %d took %.2f s (this is the slow step: the flash erase)' % (n, total))
        if bstatus != 0:
            sys.exit('block %d: the DAC reports an error (status %d, state %s)' % (n, bstatus, ST.get(state, state)))
        off += len(chunk); n += 1
    say('all %d bytes sent in %.1f s (%d blocks); finishing...' % (len(data), time.time() - t0, n))
    u.ctl(h, 0x21, DFU_DNLOAD, n, iface, data=b'', timeout=T)       # end of the download
    for _ in range(600):
        try:
            bstatus, state, poll = get_status(u, h, iface, T)
        except RuntimeError as e:
            say('the DAC is restarting (%s)' % e)
            break
        say('manifest: state %s, status %d' % (ST.get(state, state), bstatus))
        if state in (8, 2):
            break
        time.sleep(max(poll, 100) / 1000.0)
    u.l.libusb_reset_device(h)
    u.l.libusb_close(h)
    say('done. Slow blocks: %s' % (slow or 'none'))


if __name__ == '__main__':
    main()
