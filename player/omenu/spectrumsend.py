#!/usr/bin/env python3
# Test sender for the player patch's spectrum levels (scene.md "Spectrum levels by UDP", patch 1.5.13): sends a
# moving pattern to the player's UDP port 47281 at 25 frames a second, without OPPO USB Music. Run with python3 -I:
#   python3 -I spectrumsend.py <player IP> [--bands 40] [--fps 25] [--seconds 0 (forever)] [--port 47281]
#                              [--seq 0 (first seq; e.g. 4294967200 tests the wrap)] [--silence-every 0 (s: then 3 s of
#                              flags 0)] [--drop 0 (every n-th frame not sent: lost frames)] [--bad 0 (every n-th sent
#                              with a bad magic)] [--dump (one frame in hex, nothing sent)]
# The OMUSIC page must show a scene with a spectrum line, spectrum-test.on set and spectrum-fake.on absent.
import argparse, math, random, socket, struct, sys, time


def frame(seq, t, bands, flags):
    lv = []
    for i in range(bands):
        r = i / bands
        tilt = 0.75 - 0.5 * r
        kick = max(0.0, 1.0 - (t % 0.5) / 0.5) ** 2 * max(0.0, 1.0 - 4 * r)
        wave = 0.2 * math.sin(2 * math.pi * (t / 1.7 + 2 * r)) + 0.08 * math.sin(2 * math.pi * (t / 0.7 - 5 * r))
        v = tilt * 0.6 + 0.45 * kick + wave + random.uniform(-0.08, 0.08)
        lv.append(max(0, min(255, int(v * 255))))
    return b"OMSP" + struct.pack(">IBB", seq & 0xffffffff, bands, flags) + bytes(lv)


def main():
    ap = argparse.ArgumentParser(description="spectrum levels test sender (UDP)")
    ap.add_argument("ip")
    ap.add_argument("--port", type=int, default=47281)
    ap.add_argument("--bands", type=int, default=40)
    ap.add_argument("--fps", type=float, default=25.0)
    ap.add_argument("--seconds", type=float, default=0.0)
    ap.add_argument("--seq", type=int, default=0)
    ap.add_argument("--silence-every", type=float, default=0.0)
    ap.add_argument("--drop", type=int, default=0)
    ap.add_argument("--bad", type=int, default=0)
    ap.add_argument("--dump", action="store_true")
    a = ap.parse_args()
    if not 4 <= a.bands <= 48:
        sys.exit("--bands: 4..48")
    if a.dump:
        print(frame(a.seq, 0.0, a.bands, 1).hex())
        return
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    t0 = time.monotonic()
    seq, k, sent = a.seq, 0, 0
    period = 1.0 / a.fps
    try:
        while True:
            t = time.monotonic() - t0
            if a.seconds and t >= a.seconds:
                break
            quiet = a.silence_every and (t % (a.silence_every + 3.0)) >= a.silence_every
            d = frame(seq, t, a.bands, 0 if quiet else 1)
            if a.bad and k % a.bad == a.bad - 1:
                d = b"XMSP" + d[4:]
            if not (a.drop and k % a.drop == a.drop - 1):
                s.sendto(d, (a.ip, a.port))
                sent += 1
            seq, k = seq + 1, k + 1
            time.sleep(max(0.0, t0 + k * period - time.monotonic()))
    except KeyboardInterrupt:
        pass
    print("sent %d frames, last seq %d" % (sent, (seq - 1) & 0xffffffff))


if __name__ == "__main__":
    main()
