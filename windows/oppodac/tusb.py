"""OPPO's driver, driven through the API library it installs (Thesycon's TUSBAudio API, OPPOUSBAudioapi_x64.dll):
the firmware written by the app itself (no window, the progress byte by byte), and what OPPO's control panel does
(the stream format Windows is given, the sample rate). The driver holds the whole USB device, so its library is the
way to the DAC (OPPO's own update tool and control panel use the same calls).

Calls (API 4.8, checked on the library shipped with driver 3.34.0, and their order on OPPO's 2010 reference):
  TUSBAUDIO_EnumerateDevices(), TUSBAUDIO_GetDeviceCount() -> count
  TUSBAUDIO_LoadFirmwareImageFromBuffer(buffer, size, flags=0)
  TUSBAUDIO_StartDfuDownload(deviceIndex, targetIndex=0, flags=0)
  TUSBAUDIO_GetDfuStatus(&state, &currentBytes, &totalBytes, &completionStatus)
  TUSBAUDIO_EndDfuProc(), TUSBAUDIO_UnloadFirmwareImage()
  TUSBAUDIO_OpenDeviceByIndex(index, &handle), TUSBAUDIO_CloseDevice(handle)
  TUSBAUDIO_GetSupportedStreamFormats(handle, input=0, maxCount, formats[], &count): 332-byte entries
      {formatId, bitsPerSample, numberOfChannels, WCHAR name[160]} (the size read in the library's code)
  TUSBAUDIO_GetCurrentStreamFormat(handle, input=0, &format), TUSBAUDIO_SetCurrentStreamFormat(handle, 0, formatId)
  TUSBAUDIO_GetCurrentSampleRate(handle, &rate)
All return a status: 0 for success, 0xEE0000xx otherwise."""
import ctypes
import glob
import struct
import os
import time

from .common import log

STATES = {0: "idle", 1: "initializing", 2: "entering upgrade mode", 3: "writing", 4: "starting the new firmware",
          5: "finished", 6: "failed"}


def library_path():
    """The driver's API library: the one installed with this app (next to it, in driver), else OPPO's own package's."""
    import sys
    own = os.path.join(os.path.dirname(sys.executable), "driver", "OPPOUSBAudioapi_x64.dll")
    if os.path.isfile(own):
        return own
    for p in glob.glob(os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "OPPO", "*", "OPPOUSBAudioapi_x64.dll")):
        return p
    return None


class Api:
    def __init__(self):
        path = library_path()
        if not path:
            raise RuntimeError("no_oppo_driver")
        os.add_dll_directory(os.path.dirname(path))       # its custom.ini and siblings
        self.dll = ctypes.WinDLL(path)
        U, P = ctypes.c_uint, ctypes.POINTER(ctypes.c_uint)
        for name, args in (("TUSBAUDIO_GetApiVersion", []), ("TUSBAUDIO_GetDeviceCount", []), ("TUSBAUDIO_EndDfuProc", []),
                           ("TUSBAUDIO_UnloadFirmwareImage", []),
                           ("TUSBAUDIO_LoadFirmwareImageFromBuffer", [ctypes.c_char_p, U, U]),
                           ("TUSBAUDIO_StartDfuDownload", [U, U, U]),
                           ("TUSBAUDIO_GetDfuStatus", [P, P, P, P])):
            f = getattr(self.dll, name)
            f.restype, f.argtypes = U, args
        self.dll.TUSBAUDIO_EnumerateDevices.restype = U
        for name in ("TUSBAUDIO_OpenDeviceByIndex", "TUSBAUDIO_CloseDevice", "TUSBAUDIO_GetSupportedStreamFormats",
                     "TUSBAUDIO_GetCurrentStreamFormat", "TUSBAUDIO_SetCurrentStreamFormat", "TUSBAUDIO_GetCurrentSampleRate"):
            getattr(self.dll, name).restype = U
        self.version = self.dll.TUSBAUDIO_GetApiVersion()
        if self.version >> 16 != 4:
            raise RuntimeError("dfu_api_version:%x" % self.version)

    def check(self, what, status):
        if status:
            raise RuntimeError("dfu_status:%s:0x%08X" % (what, status))

    def devices(self):
        # (its wrapper passes two more registers on: zero them)
        self.check("enumerate", self.dll.TUSBAUDIO_EnumerateDevices(None, None, 0))
        return self.dll.TUSBAUDIO_GetDeviceCount()

    def open(self):
        if self.devices() < 1:
            raise RuntimeError("no_device")
        h = ctypes.c_uint()
        self.check("open", self.dll.TUSBAUDIO_OpenDeviceByIndex(0, ctypes.byref(h)))
        return h.value

    def close(self, h):
        self.dll.TUSBAUDIO_CloseDevice(h)

    def status(self):
        st, cur, tot, done = ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint()
        self.check("status", self.dll.TUSBAUDIO_GetDfuStatus(ctypes.byref(st), ctypes.byref(cur), ctypes.byref(tot), ctypes.byref(done)))
        return st.value, cur.value, tot.value, done.value


def write(image, add, progress, timeout=300):
    """Writes the firmware image (bytes) to the DAC. add(line): the log; progress(0..1): the bar."""
    api = Api()
    add("driver library: API %d.%d" % (api.version >> 16, api.version & 0xFFFF))
    n = api.devices()
    add("devices on OPPO's driver: %d" % n)
    if n != 1:
        raise RuntimeError("no_device" if n == 0 else "several_devices")
    state = api.status()[0]
    if state in (5, 6):                     # an earlier operation left unfinished
        api.dll.TUSBAUDIO_EndDfuProc()
    elif state != 0:
        raise RuntimeError("busy")
    buf = ctypes.create_string_buffer(image, len(image))
    api.check("load", api.dll.TUSBAUDIO_LoadFirmwareImageFromBuffer(buf, len(image), 0))
    add("firmware loaded: %d bytes" % len(image))
    try:
        api.check("start", api.dll.TUSBAUDIO_StartDfuDownload(0, 0, 0))
        add("update started")
        last, shown, end = None, -1, time.time() + timeout
        while time.time() < end:
            time.sleep(0.25)
            state, cur, tot, done = api.status()
            if state != last:
                add("DAC: " + STATES.get(state, "state %d" % state))
                last = state
            if tot and state == 3:
                progress(0.1 + 0.8 * cur / tot)
                step = int(10 * cur / tot)
                if step != shown:
                    shown = step
                    add("  %d of %d bytes" % (cur, tot))
            elif state == 2:
                progress(0.05)
            elif state == 4:
                progress(0.92)
            if state == 5:
                api.dll.TUSBAUDIO_EndDfuProc()
                return
            if state == 6:
                api.dll.TUSBAUDIO_EndDfuProc()
                raise RuntimeError("flash_failed: 0x%08X" % done)
        raise RuntimeError("flash_timeout")
    finally:
        api.dll.TUSBAUDIO_UnloadFirmwareImage()
        log("dfu: image unloaded")


FORMAT_SIZE = 0x14C


def _format(raw):
    fid, bits, ch = struct.unpack_from("<3I", raw)
    name = raw[12:FORMAT_SIZE].decode("utf-16le", "ignore").split("\x00")[0]
    return {"id": fid, "bits": bits, "channels": ch, "name": name}


def stream_formats():
    """The output formats the driver offers Windows (8 channels, 2 channels, 6 channels…), the current one, the
    sample rate in use. None when OPPO's driver or the DAC is not there."""
    api = Api()
    h = api.open()
    try:
        buf, n = ctypes.create_string_buffer(FORMAT_SIZE * 16), ctypes.c_uint()
        api.check("formats", api.dll.TUSBAUDIO_GetSupportedStreamFormats(h, 0, 16, buf, ctypes.byref(n)))
        formats = [_format(buf.raw[i * FORMAT_SIZE:(i + 1) * FORMAT_SIZE]) for i in range(n.value)]
        cur = ctypes.create_string_buffer(FORMAT_SIZE)
        api.check("current", api.dll.TUSBAUDIO_GetCurrentStreamFormat(h, 0, cur))
        rate = ctypes.c_uint()
        api.dll.TUSBAUDIO_GetCurrentSampleRate(h, ctypes.byref(rate))
        return {"formats": formats, "current": _format(cur.raw)["id"], "rate": rate.value or None}
    finally:
        api.close(h)


def set_stream_format(format_id):
    """Gives Windows another format (as OPPO's control panel Format tab does). Refused while something plays."""
    ids = [f["id"] for f in stream_formats()["formats"]]      # (before opening: a new enumeration ends handles)
    if int(format_id) not in ids:
        raise RuntimeError("unknown_format")
    api = Api()
    h = api.open()
    try:
        api.check("set_format", api.dll.TUSBAUDIO_SetCurrentStreamFormat(h, 0, int(format_id)))
        log("stream format set: %d" % int(format_id))
    finally:
        api.close(h)


# ---- what OPPO's control panel shows and sets (read on the UDP-205 with driver 3.34.0: one clock, "OPPO Internal
# Clock"; 8 output channels "Analogue 1..8" with volume and mute, -127..0 dB by 1 dB; channel 0 is the master) ----

ENTRY_SIZE = 0x154          # TUsbAudioClockSource and TUsbAudioChannelProperty


def _call(api, name, *args):
    f = getattr(api.dll, name)
    f.restype = ctypes.c_uint
    return f(*args)


def _text(raw, off, size):
    return raw[off:off + size].decode("utf-16le", "ignore").split("\x00")[0]


def _clock(raw):
    cid, unit, pin, valid, rate = struct.unpack_from("<5I", raw)
    return {"id": cid, "valid": bool(valid), "rate": rate, "name": _text(raw, 20, 320)}


def panel():
    """Everything OPPO's control panel shows, read only: driver and device, sample rate (and those the DAC takes),
    clock, USB streaming mode and ASIO buffer, the applications using the DAC, volume and mute per channel."""
    api = Api()
    U = ctypes.c_uint
    out = {"api": "%d.%d" % (api.version >> 16, api.version & 0xFFFF)}
    h = api.open()
    try:
        di = ctypes.create_string_buffer(24)
        if not _call(api, "TUSBAUDIO_GetDriverInfo", di):
            v = struct.unpack_from("<6I", di.raw)
            out["driver"], out["driver_flags"] = "%d.%d.%d" % v[2:5], v[5]
        dp = ctypes.create_string_buffer(1040)
        if not _call(api, "TUSBAUDIO_GetDeviceProperties", U(h), dp):
            vid, pid, rev = struct.unpack_from("<3I", dp.raw)
            out["device"] = {"vid": "%04X" % vid, "pid": "%04X" % pid, "firmware": "%x.%02x" % (rev >> 8, rev & 0xFF),
                             "maker": _text(dp.raw, 268, 256), "product": _text(dp.raw, 524, 256)}
        rate = U()
        if not _call(api, "TUSBAUDIO_GetCurrentSampleRate", U(h), ctypes.byref(rate)):
            out["rate"] = rate.value
        rates, n = (U * 32)(), U()
        if not _call(api, "TUSBAUDIO_GetSupportedSampleRates", U(h), U(32), rates, ctypes.byref(n)):
            out["rates"] = list(rates[:n.value])
        buf = ctypes.create_string_buffer(ENTRY_SIZE * 32)
        if not _call(api, "TUSBAUDIO_GetSupportedClockSources", U(h), U(32), buf, ctypes.byref(n)):
            out["clocks"] = [_clock(buf.raw[i * ENTRY_SIZE:]) for i in range(n.value)]
        cur = ctypes.create_string_buffer(ENTRY_SIZE)
        if not _call(api, "TUSBAUDIO_GetCurrentClockSource", U(h), cur):
            out["clock"] = _clock(cur.raw)
        mode, size, smallest = U(), U(), U()
        if not _call(api, "TUSBAUDIO_GetUsbStreamingMode", ctypes.byref(mode)):
            out["usb_mode"] = mode.value
        if not _call(api, "TUSBAUDIO_GetASIOBufferSize", ctypes.byref(size)):
            out["asio_buffer"] = size.value          # 0: automatic
        if out.get("rate") and not _call(api, "TUSBAUDIO_GetMinimumASIOBufferSize", U(out["rate"]), ctypes.byref(smallest)):
            out["asio_min"] = smallest.value
        a, b, c = U(), U(), U()
        if not _call(api, "TUSBAUDIO_GetClientInfo", U(h), ctypes.byref(a), ctypes.byref(b), ctypes.byref(c)):
            out["clients"] = {"streaming": bool(a.value), "wdm": b.value, "asio": c.value}
        out["channels"] = channels(api, h)
    finally:
        api.close(h)
    out.update(buffer_choices(out))
    return out


def channels(api, h):
    """Output volume and mute: the master (0) then each channel, in dB (1/256 dB in the driver)."""
    U = ctypes.c_uint
    buf, n = ctypes.create_string_buffer(ENTRY_SIZE * 64), U()
    if _call(api, "TUSBAUDIO_GetChannelProperties", U(h), U(0), U(64), buf, ctypes.byref(n)):
        return []
    found = [{"n": 0, "name": "master"}]
    for i in range(n.value):
        raw = buf.raw[i * ENTRY_SIZE:]
        idx, _inp, flags = struct.unpack_from("<3I", raw)
        lo, hi, step = struct.unpack_from("<hhH", raw, 14)
        found.append({"n": idx + 1, "name": _text(raw, 20, 320), "volume": bool(flags & 1), "mute": bool(flags & 2),
                      "min": lo / 256, "max": hi / 256, "step": step / 256})
    if len(found) > 1:
        found[0].update({k: found[1][k] for k in ("volume", "mute", "min", "max", "step")})
    for ch in found:
        v, m = ctypes.c_short(), ctypes.c_int()
        if not _call(api, "TUSBAUDIO_GetVolume", U(h), U(0), U(ch["n"]), ctypes.byref(v)):
            ch["db"] = v.value / 256
        if not _call(api, "TUSBAUDIO_GetMute", U(h), U(0), U(ch["n"]), ctypes.byref(m)):
            ch["muted"] = bool(m.value)
    return found


def set_channel(n, db=None, muted=None):
    """Volume (never above the DAC's maximum, 0 dB) and mute of the master (0) or one output channel (1..8)."""
    api = Api()
    U = ctypes.c_uint
    h = api.open()
    try:
        ch = next((c for c in channels(api, h) if c["n"] == int(n)), None)
        if not ch:
            raise RuntimeError("unknown_channel")
        if db is not None:
            db = max(ch["min"], min(ch["max"], round(float(db) / ch["step"]) * ch["step"]))
            api.check("volume", _call(api, "TUSBAUDIO_SetVolume", U(h), U(0), U(int(n)), ctypes.c_ushort(int(db * 256) & 0xFFFF)))
            log("volume %s: %.0f dB" % (ch["name"], db))
        if muted is not None:
            api.check("mute", _call(api, "TUSBAUDIO_SetMute", U(h), U(0), U(int(n)), ctypes.c_ushort(1 if muted else 0)))
            log("mute %s: %s" % (ch["name"], bool(muted)))
        return channels(api, h)
    finally:
        api.close(h)


# USB streaming modes, as OPPO's control panel offers them (the value is what the driver takes; "Minimum latency" and
# a 64-sample ASIO buffer only when the driver's flags have no 0x4)
USB_MODES = (1, 2, 4, 8, 12, 16, 32)


def buffer_choices(info):
    """The USB modes and ASIO buffer sizes to offer (0 = automatic), from what panel() read."""
    low = not (info.get("driver_flags", 0) & 4)
    top = min(32768, max(info.get("rates") or [327680]) // 10)
    sizes, n = [0], 64 if low else 128
    while n <= top:
        sizes.append(n)
        n *= 2
    return {"usb_modes": [m for m in USB_MODES if low or m != 1], "asio_sizes": sizes}


def set_buffers(usb_mode=None, asio_buffer=None):
    """The driver's USB streaming mode and ASIO buffer size (for every application, kept by the driver)."""
    info = panel()
    ch = buffer_choices(info)
    if usb_mode is not None and int(usb_mode) not in ch["usb_modes"]:
        raise RuntimeError("unknown_mode")
    if asio_buffer is not None and int(asio_buffer) not in ch["asio_sizes"]:
        raise RuntimeError("unknown_size")
    api = Api()
    api.devices()                              # (the calls below need an enumeration first)
    if usb_mode is not None:
        api.check("usb_mode", _call(api, "TUSBAUDIO_SetUsbStreamingMode", ctypes.c_uint(int(usb_mode))))
        log("USB streaming mode: %d" % int(usb_mode))
    if asio_buffer is not None:
        api.check("asio_buffer", _call(api, "TUSBAUDIO_SetASIOBufferSize", ctypes.c_uint(int(asio_buffer))))
        log("ASIO buffer: %d" % int(asio_buffer))
    return panel()
