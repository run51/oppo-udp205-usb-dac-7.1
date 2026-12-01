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
