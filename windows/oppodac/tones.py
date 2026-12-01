"""The test of the 8 channels: two short beeps on one speaker, played on the OPPO's USB DAC (WASAPI, exclusive mode,
8 channels). The OPPO keeps its outputs muted about 3.5 s when a USB stream starts: 4 s of silence come first."""
import math
import struct
import threading

from .common import log

RATE = 48000
# Windows' 7.1 order (WAVE_FORMAT_EXTENSIBLE): front L, front R, centre, LFE, back L, back R, side L, side R
CHANNELS = {"fl": 0, "fr": 1, "c": 2, "lfe": 3, "bl": 4, "br": 5, "sl": 6, "sr": 7}
lock = threading.Lock()


def oppo_output():
    """The OPPO's output (WASAPI first), with its channel count."""
    import sounddevice as sd
    apis = sd.query_hostapis()
    best = None
    for i, d in enumerate(sd.query_devices()):
        if d["max_output_channels"] <= 0 or "OPPO" not in d["name"].upper():
            continue
        api = apis[d["hostapi"]]["name"]
        score = (2 if "WASAPI" in api else 1 if "WDM" in api else 0, d["max_output_channels"])
        if best is None or score > best[0]:
            best = (score, i, d, api)
    if not best:
        raise RuntimeError("no_oppo_output")
    return best[1], best[2], best[3]


def beeps(channel, channels=8, lead=4.0):
    """16-bit frames: `lead` s of silence, then two 0.5 s tones (1 kHz, 60 Hz on the LFE) with 0.3 s between."""
    idx = CHANNELS[channel]
    freq = 60.0 if channel == "lfe" else 1000.0
    amp = 0.25 * 32767
    frames = []
    silence = [0] * channels
    frames.extend([silence] * int(lead * RATE))
    for n in range(2):
        length = int(0.5 * RATE)
        fade = int(0.01 * RATE)
        for i in range(length):
            env = min(1.0, i / fade, (length - i) / fade)
            v = [0] * channels
            v[idx] = int(amp * env * math.sin(2 * math.pi * freq * i / RATE))
            frames.append(v)
        if n == 0:
            frames.extend([silence] * int(0.3 * RATE))
    frames.extend([silence] * int(0.3 * RATE))
    return b"".join(struct.pack("<%dh" % channels, *f) for f in frames)


def play(channel):
    """Plays the two beeps on one speaker; returns when done. Errors: no_oppo_output, not_8_channels, busy, …"""
    import sounddevice as sd
    if channel not in CHANNELS:
        raise RuntimeError("unknown_channel")
    if not lock.acquire(blocking=False):
        raise RuntimeError("busy")
    try:
        index, dev, api = oppo_output()
        if dev["max_output_channels"] < 8:
            raise RuntimeError("not_8_channels")
        data = beeps(channel)
        extra = sd.WasapiSettings(exclusive=True) if "WASAPI" in api else None
        log("channel test: %s on %s (%s)" % (channel, dev["name"], api))
        with sd.RawOutputStream(samplerate=RATE, channels=8, dtype="int16", device=index, extra_settings=extra) as s:
            s.write(data)
    finally:
        lock.release()
