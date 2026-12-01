"""A player that is not jailbroken yet: one USB stick that does it all.

The stick holds the community's free automatic jailbreak (AVForums, "FREE Oppo and Clones Jailbreak": Liwil's
Auto_jb V1.1, as cle2000 published it on MEGA), downloaded here and checked against the SHA-256 of the files tried,
plus this release's player patch, chained by all.sh:
  1st start (OPPO's own firmware runs a stick's AutoScript/AutoScript.TSS): the player's memory backed up to the stick
      (the dd list of the thread's "NAND dump" AutoScript), then Auto_jb: OPPO's firmware update started from the
      stick with the jailbroken main program swapped in; the player updates and restarts by itself;
  2nd start (jailbroken): the player patch (AutoScript/install.sh, as on a patch stick); then the tray opens.
This app provides neither the jailbreak nor OPPO's firmware: it fetches the files, unchanged, from the project's files
repository (run51/oppo-udp20x-files, release files-v1), else from where the thread links them (MEGA).
Back on the PC, read_stick() reads the logs and keeps the backup in the app's data."""
import base64
import hashlib
import json
import os
import shutil
import struct
import time
import urllib.request

from .common import data_dir, log

POST = "https://www.avforums.com/threads/free-oppo-and-clones-jailbreak.2332399/"
# Where the files are kept (unchanged, checked by the same SHA-256): first the release of the project's files repository
# (its manifest.json says the same), then the thread's MEGA links. Each package: the files of its stick, as
# (path on the stick, file of the release, size, SHA-256). "jailbreak": Auto_jb V1.1; "undo": Auto_ujb V1.1, back to
# OPPO's own firmware (a B&O USA player goes back to the US 65-0131).
FILES = "https://github.com/run51/oppo-udp20x-files/releases/download/files-v1/"
PACKAGES = {"USA": "UDP20X-65-0131", "EU": "UDP20XEU-65-0131", "RU": "UDP20XRU-65-0131", "AU": "UDP20XAU-65-0131",
            "EUBO": "B&O EUBO 65-0131", "USBO": "B&O UDP20XBO-60-0625"}
PKG = {
    ("jailbreak", "AU"): ("https://mega.nz/folder/BQQH2QoQ#1eVOuvVCCFo9fKwLxAC1Ow", [
        ("AutoScript/AutoScript.TSS", "jb-AutoScript.TSS", 82, "a7f62eceb29d34c27288c8db8ae5e8766fb48230b804d345dee61cc55a58eff7"),
        ("AutoScript/jb_stk_bdpprog.sh", "jb_stk_bdpprog.sh", 3229, "9e41b0982b356178142a34450de29c62f4531e3ec8d5f2c9f4217049e864a207"),
        ("MAIN20XCN_RU.bin", "MAIN20XCN_RU.bin", 138015408, "8c7c1c709771c139df60b82b991c2f1b0f15223e7d70589e10ab104b9d6a6e8f"),
        ("UDP20XAU.bin", "UDP20XAU.bin", 138086400, "01381b7280a58262f1d22bcfaaa4e65be080de28d5a970da5eccf61ab45641eb"),
    ]),
    ("jailbreak", "EU"): ("https://mega.nz/folder/0NIjHZ4R#NJ5TY-slHfEU01fdnp0vvg", [
        ("AutoScript/AutoScript.TSS", "jb-AutoScript.TSS", 82, "a7f62eceb29d34c27288c8db8ae5e8766fb48230b804d345dee61cc55a58eff7"),
        ("AutoScript/jb_stk_bdpprog.sh", "jb_stk_bdpprog.sh", 3229, "9e41b0982b356178142a34450de29c62f4531e3ec8d5f2c9f4217049e864a207"),
        ("MAIN20XCN_RU.bin", "MAIN20XCN_RU.bin", 138015408, "8c7c1c709771c139df60b82b991c2f1b0f15223e7d70589e10ab104b9d6a6e8f"),
        ("UDP20XEU.bin", "UDP20XEU.bin", 138086400, "954aa2f5c4c921e327d91267fa8ffc632976920f2cf98cec573873921b70417d"),
    ]),
    ("jailbreak", "EUBO"): ("https://mega.nz/folder/FBR3UKCS#gtLQINclsAI-ErB2eowwsQ", [
        ("AutoScript/AutoScript.TSS", "jb-AutoScript.TSS", 82, "a7f62eceb29d34c27288c8db8ae5e8766fb48230b804d345dee61cc55a58eff7"),
        ("AutoScript/jb_stk_bdpprog.sh", "jb_stk_bdpprog-EUBO.sh", 3378, "775ee7aa8808d57164479d78f93328a85f7a35916de7e1edba964673ebc5a24b"),
        ("MAIN20XCN_RU.bin", "MAIN20XCN_RU.bin", 138015408, "8c7c1c709771c139df60b82b991c2f1b0f15223e7d70589e10ab104b9d6a6e8f"),
        ("UDP20XEUBO.bin", "UDP20XEUBO.bin", 138086400, "2eada44566be656617da8bba511ab828df12fdf5a2c870badcb2d61a84c2d1b6"),
    ]),
    ("jailbreak", "RU"): ("https://mega.nz/folder/tUJhRJBT#kam4TF21iCsGzhKHObqL-w", [
        ("AutoScript/AutoScript.TSS", "jb-AutoScript.TSS", 82, "a7f62eceb29d34c27288c8db8ae5e8766fb48230b804d345dee61cc55a58eff7"),
        ("AutoScript/jb_stk_bdpprog.sh", "jb_stk_bdpprog.sh", 3229, "9e41b0982b356178142a34450de29c62f4531e3ec8d5f2c9f4217049e864a207"),
        ("MAIN20XCN_RU.bin", "MAIN20XCN_RU.bin", 138015408, "8c7c1c709771c139df60b82b991c2f1b0f15223e7d70589e10ab104b9d6a6e8f"),
        ("UDP20XRU.bin", "UDP20XRU.bin", 138086400, "7d444a2f343503defbdc05dcc9f3edb9d37c43bbe485387aa3c21648827be79b"),
    ]),
    ("jailbreak", "USA"): ("https://mega.nz/folder/kYAl0CiC#h3Z9E_Ye7m9fNIqftl8g0w", [
        ("AutoScript/AutoScript.TSS", "jb-AutoScript.TSS", 82, "a7f62eceb29d34c27288c8db8ae5e8766fb48230b804d345dee61cc55a58eff7"),
        ("AutoScript/jb_stk_bdpprog.sh", "jb_stk_bdpprog.sh", 3229, "9e41b0982b356178142a34450de29c62f4531e3ec8d5f2c9f4217049e864a207"),
        ("MAIN20XCN_RU.bin", "MAIN20XCN_RU.bin", 138015408, "8c7c1c709771c139df60b82b991c2f1b0f15223e7d70589e10ab104b9d6a6e8f"),
        ("UDP20X.bin", "UDP20X.bin", 138086400, "20dd66cf6a1db79a28a435f283697aae25b096dae22ca9fa52f0dc35142f8b04"),
    ]),
    ("jailbreak", "USBO"): ("https://mega.nz/folder/wYpX0DCS#x4I7ID4ny1XrXqNIhcTTeg", [
        ("AutoScript/AutoScript.TSS", "jb-AutoScript.TSS", 82, "a7f62eceb29d34c27288c8db8ae5e8766fb48230b804d345dee61cc55a58eff7"),
        ("AutoScript/jb_stk_bdpprog.sh", "jb_stk_bdpprog-USBO.sh", 3533, "c087663840be52ea63092d57c7e71e7a3f208cb9b4ee8b33e7e775f5e8fdaaa1"),
        ("MAIN20XCN_RU.bin", "MAIN20XCN_RU.bin", 138015408, "8c7c1c709771c139df60b82b991c2f1b0f15223e7d70589e10ab104b9d6a6e8f"),
        ("UDP20XBO.bin", "UDP20XBO.bin", 138045440, "982e2d9b6aaf952930eca85b07f0c8c45921613732aca3c8f4f15da5b9c5ac4d"),
    ]),
    ("undo", "AU"): ("https://mega.nz/folder/tYIWzS5I#Nc6BTxmkXmbebMhqIi2gUg", [
        ("AutoScript/AutoScript.TSS", "ujb-AutoScript.TSS", 83, "5dbe138450c5483c107f67c7bd10140bb5bdeb5459b6a5b0c8672d0184367a92"),
        ("AutoScript/ujb_stk_bdpprog.sh", "ujb_stk_bdpprog.sh", 3549, "4f2827e978161c1e99e6e81b871fa7c1c892df711df9d4f9da1228bfe3f6a918"),
        ("UDP20XAU.bin", "UDP20XAU.bin", 138086400, "01381b7280a58262f1d22bcfaaa4e65be080de28d5a970da5eccf61ab45641eb"),
        ("bdpprog_AU", "bdpprog_AU", 19360584, "e886bc9709b1a755bcd0241fa7e6ed2f7f449f02ddefc70593329a5e384838ad"),
    ]),
    ("undo", "EU"): ("https://mega.nz/folder/tNRxSADQ#IGre11l9VhCSxDuKNA5q6w", [
        ("AutoScript/AutoScript.TSS", "ujb-AutoScript.TSS", 83, "5dbe138450c5483c107f67c7bd10140bb5bdeb5459b6a5b0c8672d0184367a92"),
        ("AutoScript/ujb_stk_bdpprog.sh", "ujb_stk_bdpprog.sh", 3549, "4f2827e978161c1e99e6e81b871fa7c1c892df711df9d4f9da1228bfe3f6a918"),
        ("UDP20XEU.bin", "UDP20XEU.bin", 138086400, "954aa2f5c4c921e327d91267fa8ffc632976920f2cf98cec573873921b70417d"),
        ("bdpprog_eu", "bdpprog_eu", 19360584, "2ced634d51786580f7b8140582438c9407735fdf6e12c53139d05a5b0d199a7a"),
    ]),
    ("undo", "EUBO"): ("https://mega.nz/folder/VdYGSK4T#ywZuMYXNjIy4UTf-OP82XQ", [
        ("AutoScript/AutoScript.TSS", "ujb-AutoScript.TSS", 83, "5dbe138450c5483c107f67c7bd10140bb5bdeb5459b6a5b0c8672d0184367a92"),
        ("AutoScript/ujb_stk_bdpprog.sh", "ujb_stk_bdpprog-EUBO.sh", 3631, "69df54f048e5b14f645dd651f9646e4da79b826f803375938fd11a652f5f476b"),
        ("UDP20XEUBO.bin", "UDP20XEUBO.bin", 138086400, "2eada44566be656617da8bba511ab828df12fdf5a2c870badcb2d61a84c2d1b6"),
        ("bdpprog_eubo", "bdpprog_eubo", 19360624, "d1bdb211ede8721bc3b9dfb070157c5a02996eda700f8c8195c49ea382e988fa"),
    ]),
    ("undo", "RU"): ("https://mega.nz/folder/cBJSQBKD#XEQVGwBi6-xPpuAP_sud9g", [
        ("AutoScript/AutoScript.TSS", "ujb-AutoScript.TSS", 83, "5dbe138450c5483c107f67c7bd10140bb5bdeb5459b6a5b0c8672d0184367a92"),
        ("AutoScript/ujb_stk_bdpprog.sh", "ujb_stk_bdpprog.sh", 3549, "4f2827e978161c1e99e6e81b871fa7c1c892df711df9d4f9da1228bfe3f6a918"),
        ("UDP20XRU.bin", "UDP20XRU.bin", 138086400, "7d444a2f343503defbdc05dcc9f3edb9d37c43bbe485387aa3c21648827be79b"),
        ("bdpprog_ru", "bdpprog_ru", 19360584, "20a81dee2dc06d890ed4bfc2bd9c88b3acb64a488bfcfccb44a070aa4bc76c37"),
    ]),
    ("undo", "USA"): ("https://mega.nz/folder/FNYCCaiL#oH-QmXwa2TOmBWVs2DI5Mg", [
        ("AutoScript/AutoScript.TSS", "ujb-AutoScript.TSS", 83, "5dbe138450c5483c107f67c7bd10140bb5bdeb5459b6a5b0c8672d0184367a92"),
        ("AutoScript/ujb_stk_bdpprog.sh", "ujb_stk_bdpprog.sh", 3549, "4f2827e978161c1e99e6e81b871fa7c1c892df711df9d4f9da1228bfe3f6a918"),
        ("UDP20X.bin", "UDP20X.bin", 138086400, "20dd66cf6a1db79a28a435f283697aae25b096dae22ca9fa52f0dc35142f8b04"),
        ("bdpprog_us", "bdpprog_us", 19364680, "88d919b388f1dc751f79bc69198660658ee0466d46180273f3cf1a76f2e1a780"),
    ]),
    ("undo", "USBO"): ("https://mega.nz/folder/IJ4CWBQC#4uWuZW0NKRAB7-_dzB-ouw", [
        ("AutoScript/AutoScript.TSS", "ujb-AutoScript.TSS", 83, "5dbe138450c5483c107f67c7bd10140bb5bdeb5459b6a5b0c8672d0184367a92"),
        ("AutoScript/ujb_stk_bdpprog.sh", "ujb_stk_bdpprog.sh", 3549, "4f2827e978161c1e99e6e81b871fa7c1c892df711df9d4f9da1228bfe3f6a918"),
        ("UDP20X.bin", "UDP20X.bin", 138086400, "20dd66cf6a1db79a28a435f283697aae25b096dae22ca9fa52f0dc35142f8b04"),
        ("bdpprog_us", "bdpprog_us", 19364680, "88d919b388f1dc751f79bc69198660658ee0466d46180273f3cf1a76f2e1a780"),
    ]),
}
# the player's memory, as the thread's "NAND dump" AutoScript copies it (/dev/mtdN -> name.bin), and /acfg/sm.dat
NAND = ("boot_1", "part_info_1", "part_info_2", "mac_addr_1", "mac_addr_2", "key_block_1", "key_block_2", "fe_bin_1",
        "fe_bin_2", "fe_test_data", "fe_parameters", "fe_power_curve", "kernel_1", "kernel_2", "initrd_1",
        "rootfs_normal_1", "rootfs_enc_it_1", "upg_status", "fast_init_logo", "fast_init_param", "log_raw", "set_raw",
        "ubi0")
NEEDED_MB = 900            # the two firmwares (276 MB), the backup (515 MB), the patch, some room


def region_of(firmware):
    """The package for the player's firmware as #QVR gives it ("UDP20X-65-0131", "20XRU-65-0131"…), or None."""
    fw = (firmware or "").upper()
    for key, test in (("EUBO", "EUBO"), ("USBO", "20XBO"), ("RU", "20XRU"), ("EU", "20XEU"), ("AU", "20XAU"),
                      ("USA", "20X-")):
        if test in fw:
            return key
    return None


# ---------------------------------------------------------------------------------------------- MEGA (public folders)

def _b64(s):
    s = s.replace("-", "+").replace("_", "/").replace(",", "")
    return base64.b64decode(s + "=" * (-len(s) % 4))


def _aes(mode, key, data, iv=None):
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
    m = {"ecb": modes.ECB(), "cbc": modes.CBC(iv or b"\0" * 16)}[mode]
    d = Cipher(algorithms.AES(key), m).decryptor()
    return d.update(data) + d.finalize()


def _file_key(k):
    k = struct.unpack(">8I", k)
    key = struct.pack(">4I", k[0] ^ k[4], k[1] ^ k[5], k[2] ^ k[6], k[3] ^ k[7])
    return key, struct.pack(">2I", k[4], k[5]) + b"\0" * 8


def _api(payload, folder):
    req = urllib.request.Request("https://g.api.mega.co.nz/cs?id=0&n=" + folder, data=json.dumps([payload]).encode(),
                                 headers={"Content-Type": "application/json", "User-Agent": "OPPO-DAC-7.1"})
    with urllib.request.urlopen(req, timeout=60) as r:
        out = json.load(r)
    if isinstance(out, int) or isinstance(out[0], int):
        raise RuntimeError("mega_error:%s" % (out if isinstance(out, int) else out[0]))
    return out[0]


def _listing(link):
    """{path inside the package (no top folder): (handle, 32-byte key)} of a public MEGA folder."""
    folder, key = link.split("/folder/")[1].split("#")
    key = _b64(key)
    res = _api({"a": "f", "c": 1, "r": 1, "ca": 1}, folder)
    dirs = {n["h"] for n in res["f"] if n["t"] == 1}
    names, files = {}, {}
    for n in res["f"]:
        entries = [e.split(":", 1) for e in n["k"].split("/") if ":" in e]
        own = next((e for e in entries if e[0] in dirs), entries[0])
        k = _aes("ecb", key, _b64(own[1]))
        akey = _file_key(k)[0] if n["t"] == 0 else k
        raw = _aes("cbc", akey, _b64(n["a"])).rstrip(b"\0")
        name = json.loads(raw[4:].decode("utf-8", "replace")).get("n") if raw.startswith(b"MEGA") else None
        names[n["h"]] = (name, n.get("p"))
        if n["t"] == 0:
            files[n["h"]] = k
    out = {}
    for h, k in files.items():
        parts, p = [names[h][0]], names[h][1]
        while p in names:
            parts.append(names[p][0])
            p = names[p][1]
        out["/".join(reversed(parts[:-1]))] = (h, k)          # (the package's own top folder left out)
    return folder, out


def _download(folder, handle, key, target, size, progress):
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
    url = _api({"a": "g", "g": 1, "n": handle}, folder)["g"]
    aes_key, iv = _file_key(key)
    dec = Cipher(algorithms.AES(aes_key), modes.CTR(iv)).decryptor()
    sha, done = hashlib.sha256(), 0
    with urllib.request.urlopen(url, timeout=120) as r, open(target + ".part", "wb") as f:
        while True:
            chunk = r.read(1 << 20)
            if not chunk:
                break
            plain = dec.update(chunk)
            sha.update(plain)
            f.write(plain)
            done += len(plain)
            progress(done / float(size or 1))
    os.replace(target + ".part", target)
    return sha.hexdigest()


def _sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def _from_files(asset, local, size, digest, add, progress):
    """The file from the project's files release; False (MEGA next) when it is not there or not the one expected."""
    add("downloading %s (%d MB)" % (asset, size // 1000000))
    try:
        req = urllib.request.Request(FILES + asset, headers={"User-Agent": "OPPO-DAC-7.1"})
        sha, done = hashlib.sha256(), 0
        with urllib.request.urlopen(req, timeout=60) as r, open(local + ".part", "wb") as f:
            for chunk in iter(lambda: r.read(1 << 20), b""):
                sha.update(chunk)
                f.write(chunk)
                done += len(chunk)
                progress(done / float(size))
        if done == size and sha.hexdigest() == digest:
            os.replace(local + ".part", local)
            return True
        add("  %s: not the file expected, left out" % asset)
    except OSError as ex:
        add("  not from the files release (%s)" % (getattr(ex, "code", None) or ex))
    try:
        os.remove(local + ".part")
    except OSError:
        pass
    return False


def table(kind, region):
    """[(path on the stick, file of the release, size, SHA-256, MEGA folder, path in it)] of a package: from the files
    repository's manifest.json (read once a day: a changed link is fixed there, for every app), else the table above."""
    key = "%s-%s" % (kind, region)
    cache = os.path.join(data_dir(), "jailbreak", "manifest.json")
    m = None
    try:
        if not os.path.isfile(cache) or time.time() - os.path.getmtime(cache) > 24 * 3600:
            req = urllib.request.Request(FILES + "manifest.json", headers={"User-Agent": "OPPO-DAC-7.1"})
            with urllib.request.urlopen(req, timeout=20) as r:
                data = r.read()
            json.loads(data)
            os.makedirs(os.path.dirname(cache), exist_ok=True)
            with open(cache, "wb") as f:
                f.write(data)
        with open(cache, encoding="utf-8") as f:
            m = json.load(f)
    except (OSError, ValueError) as ex:
        log("files manifest not read (%s): the app's own table" % ex)
    if m and key in m.get("packages", {}):
        out = []
        for path, asset in sorted(m["packages"][key].items()):
            f = m["files"][asset]
            out.append((path, asset, f["size"], f["sha256"], f["mega"], f["path"]))
        return out
    if (kind, region) not in PKG:
        raise RuntimeError("unknown_region")
    link, want = PKG[(kind, region)]
    return [(path, asset, size, digest, link, path) for path, asset, size, digest in want]


def fetch(kind, region, add, progress, skip=()):
    """A package's files in the app's data (downloaded once), each one checked: {path on the stick: local file}."""
    want = [w for w in table(kind, region) if w[0] not in skip]
    cache = os.path.join(data_dir(), "jailbreak", "%s-%s" % (kind, region))
    listings = {}
    total = float(sum(w[2] for w in want))
    before = 0
    out = {}
    for path, asset, size, digest, link, mega_path in want:
        local = os.path.join(cache, *path.split("/"))
        os.makedirs(os.path.dirname(local), exist_ok=True)
        step = lambda x, b=before, sz=size: progress((b + x * sz) / total)
        if os.path.isfile(local) and os.path.getsize(local) == size and _sha(local) == digest:
            add("%s: already here, checked" % path)
        elif _from_files(asset, local, size, digest, add, step):
            add("%s: checked (SHA-256)" % path)
        else:
            if link not in listings:
                add("MEGA: %s" % link.split("#")[0])
                listings[link] = _listing(link)
            folder, listing = listings[link]
            if mega_path not in listing:
                raise RuntimeError("jb_file_missing:%s" % path)
            add("downloading %s from MEGA (%d MB)" % (path, size // 1000000))
            got = _download(folder, listing[mega_path][0], listing[mega_path][1], local, size, step)
            if got != digest or os.path.getsize(local) != size:
                os.remove(local)
                raise RuntimeError("jb_file_changed:%s" % path)    # (not the file tried: never written to a stick)
            add("%s: checked (SHA-256)" % path)
        before += size
        progress(before / total)
        out[path] = local
    return out


# ---------------------------------------------------------------------------------------------- the stick

ALL_SH = r"""#!/bin/sh
# OPPO DAC 7.1 - all-in-one stick, written by the app. 1st start (OPPO's firmware): the player's memory backed up to
# NAND_backup/, then the community's Auto_jb (jb_stk_bdpprog.sh); the player updates and restarts by itself.
# 2nd start (jailbroken): the player patch (install.sh); the tray opens. Later starts: nothing.
S=/mnt/sda1
L=$S/oppo-dac71-setup.log
say() { echo "$*" >> $L; sync; }
tray() { echo -e "drv.ir.rx.sq 0xaf000\nquit" | cliprog; }
grep -q "^ALL DONE" $L 2>/dev/null && exit 0
grep -q "FAILED:" $L 2>/dev/null && exit 0     # (stopped: the app makes the stick again)
if [ ! -f /usr/local/bin/bdpprog.1 ]; then
  say "start 1: OPPO's own firmware ($(cat /proc/version 2>/dev/null | cut -c1-40))"
  if [ ! -f $S/NAND_backup/done ]; then
    say "backup of the player's memory"
    mkdir -p $S/NAND_backup
    ok=1; n=1
    for name in __NAND__; do
      dd if=/dev/mtd$n of=$S/NAND_backup/$name.bin 2>/dev/null || { ok=0; say "  mtd$n ($name) FAILED"; }
      n=$((n+1))
    done
    cp /acfg/sm.dat $S/NAND_backup/ 2>/dev/null || say "  sm.dat not copied"
    sync; sync
    if [ $ok = 1 ]; then echo ok > $S/NAND_backup/done; sync; say "backup: done"; else say "BACKUP FAILED: nothing else done"; tray; exit 1; fi
  fi
  say "jailbreak (Auto_jb)"
  sh $S/AutoScript/jb_stk_bdpprog.sh
  if grep -q "JB successfuly done" $S/install_jb.log 2>/dev/null; then
    say "jailbreak: started, the player updates and restarts by itself (then the patch)"
    exit 0
  fi
  say "JAILBREAK FAILED: see install_jb.log (the player keeps OPPO's firmware)"
  tray; exit 1
fi
say "start 2: jailbroken"
sh $S/AutoScript/install.sh
say "patch: $(cat $S/oppo-dac71-result.txt 2>/dev/null)"
say "ALL DONE"
sync
tray
"""
TSS = "CLI(CLI_exec /mnt/sda1/AutoScript/all.sh)\n"            # (LF, as the patch's and Auto_jb's own)
OLD = ("oppo-dac71-setup.log", "install_jb.log", "oppo-dac71-result.txt", "oppo-dac71.log")


def write_stick(drive, region, patch_files, add, progress):
    """The all-in-one stick on drive ("E:\\"): FAT32 with room needed; what it held of an earlier stick removed."""
    files = fetch("jailbreak", region, add, lambda x: progress(0.05 + 0.6 * x), skip=("AutoScript/AutoScript.TSS",))
    add("writing the stick %s" % drive)
    root = os.path.join(drive, "AutoScript")
    if os.path.isdir(root):
        shutil.rmtree(root)
    for name in OLD:
        try:
            os.remove(os.path.join(drive, name))
        except OSError:
            pass
    if os.path.isdir(os.path.join(drive, "NAND_backup")):
        shutil.rmtree(os.path.join(drive, "NAND_backup"))
    _clear(drive)
    big = [(p, l) for p, l in files.items() if p.endswith(".bin")]
    for i, (path, local) in enumerate(big):
        add("  %s" % path)
        _copy(local, os.path.join(drive, path), lambda x, i=i: progress(0.65 + 0.33 * (i + x) / len(big)))
    os.makedirs(root, exist_ok=True)
    shutil.copyfile(files["AutoScript/jb_stk_bdpprog.sh"], os.path.join(root, "jb_stk_bdpprog.sh"))
    for name, data in patch_files.items():
        if name == "AutoScript.TSS":
            continue
        p = os.path.join(root, *name.split("/"))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(data)
    if "all.sh" not in patch_files:                       # (a release before all.sh was in the patch's folder)
        with open(os.path.join(root, "all.sh"), "wb") as f:
            f.write(ALL_SH.replace("__NAND__", " ".join(NAND)).encode())
    with open(os.path.join(root, "AutoScript.TSS"), "wb") as f:
        f.write(TSS.encode())
    add("  AutoScript: all.sh, jb_stk_bdpprog.sh, the player patch")
    progress(1.0)


def _clear(drive):
    """What an earlier jailbreak or undo stick left at the root (firmwares, programs, logs)."""
    for f in os.listdir(drive):
        u = f.upper()
        if (u.startswith(("MAIN20X", "UDP20X")) and u.endswith(".BIN")) or u.startswith("BDPPROG_") or \
                f in OLD + ("revert_stock_ujb.log",):
            os.remove(os.path.join(drive, f))


def write_undo_stick(drive, region, add, progress):
    """The way back to OPPO's own firmware (Auto_ujb V1.1 of the region, as published): three starts, the tray opens
    at the end; its log revert_stock_ujb.log on the stick."""
    files = fetch("undo", region, add, lambda x: progress(0.05 + 0.6 * x))
    add("writing the stick %s" % drive)
    root = os.path.join(drive, "AutoScript")
    if os.path.isdir(root):
        shutil.rmtree(root)
    _clear(drive)
    paths = sorted(files)
    for i, path in enumerate(paths):
        add("  %s" % path)
        dst = os.path.join(drive, *path.split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        _copy(files[path], dst, lambda x, i=i: progress(0.65 + 0.33 * (i + x) / len(paths)))
    add("the stick is ready: OPPO on (jailbroken), the stick at the back, then leave it: it restarts twice, the tray opens at the end")
    progress(1.0)


def read_undo(drive):
    try:
        with open(os.path.join(drive, "revert_stock_ujb.log"), encoding="utf-8", errors="replace") as f:
            text = f.read().strip()
    except OSError:
        text = None
    return {"log": text, "done": bool(text and "Undo JB successfuly done" in text)}


def _copy(src, dst, progress):
    size, done = os.path.getsize(src), 0
    with open(src, "rb") as a, open(dst, "wb") as b:
        for chunk in iter(lambda: a.read(4 << 20), b""):
            b.write(chunk)
            done += len(chunk)
            progress(done / float(size))
        b.flush()
        os.fsync(b.fileno())


def read_stick(drive):
    """What the stick says after the OPPO: each stage, and the backup kept in the app's data (once)."""
    def text(name):
        try:
            with open(os.path.join(drive, name), encoding="utf-8", errors="replace") as f:
                return f.read().strip()
        except OSError:
            return None
    setup, jb, patch = text("oppo-dac71-setup.log"), text("install_jb.log"), text("oppo-dac71-result.txt")
    out = {"setup": setup, "jailbreak": jb, "patch": patch, "done": bool(setup and "ALL DONE" in setup),
           "jailbroken": bool(jb and "JB successfuly done" in jb), "patched": bool(patch and "INSTALLED" in patch),
           "backup": None}
    src = os.path.join(drive, "NAND_backup")
    if os.path.isfile(os.path.join(src, "done")):
        names = [n + ".bin" for n in NAND] + ["sm.dat"]
        size = sum(os.path.getsize(os.path.join(src, n)) for n in names if os.path.isfile(os.path.join(src, n)))
        # kept once per player (its MAC address block names it)
        ident = _sha(os.path.join(src, "mac_addr_1.bin"))[:10] if os.path.isfile(os.path.join(src, "mac_addr_1.bin")) else "player"
        keep = os.path.join(data_dir(), "player-backup")
        os.makedirs(keep, exist_ok=True)
        have = [d for d in os.listdir(keep) if d.startswith(ident + "_")]
        if have:
            dest = os.path.join(keep, sorted(have)[-1])
        else:
            dest = os.path.join(keep, ident + "_" + time.strftime("%Y-%m-%d_%H%M"))
            os.makedirs(dest + ".part", exist_ok=True)
            for n in names:
                if os.path.isfile(os.path.join(src, n)):
                    shutil.copyfile(os.path.join(src, n), os.path.join(dest + ".part", n))
            os.replace(dest + ".part", dest)
            log("player backup kept: %s (%d bytes)" % (dest, size))
        kept = {"folder": dest}
        out["backup"] = {"files": sum(os.path.isfile(os.path.join(src, n)) for n in names), "size": size,
                         "kept": kept["folder"]}
    return out
