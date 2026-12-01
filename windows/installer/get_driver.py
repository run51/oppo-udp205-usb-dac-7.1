"""OPPO's USB driver 3.34.0 for the installer: downloaded from OPPO Japan (a Wayback Machine copy if gone), its
SHA-256 checked, and only the driver taken out of it (a 7-Zip self-extracting setup): the two INF packages with their
Microsoft-signed catalogs and .sys files, the driver's API and ASIO libraries, custom.ini. OPPO's control panel, update
tool, spy tool and setup are left out: OPPO DAC 7.1 does their work.
    python installer/get_driver.py [driver_setup.exe]   ->  installer/driver/
Needs py7zr (pip install py7zr)."""
import hashlib
import os
import re
import shutil
import sys
import urllib.request

URLS = ("https://dl.oppodigital.jp/driver/oppo_usb_dac_DriverSetup_v3.34.0.exe",
        "https://web.archive.org/web/20240823062519id_/https://dl.oppodigital.jp/driver/oppo_usb_dac_DriverSetup_v3.34.0.exe")
SHA256 = "6d7241b8c5b90e5951d5ce1c65ec0922226fd601990cac604cf6b5df6de5dacf"
KEEP = ("OPPOUSBAudio.inf", "OPPOUSBAudioks.inf", "oppousbaudio.cat", "oppousbaudioks.cat",
        "OPPOUSBAudio.sys", "OPPOUSBAudio_x64.sys", "OPPOUSBAudioks.sys", "OPPOUSBAudioks_x64.sys",
        "OPPOUSBAudioapi.dll", "OPPOUSBAudioapi_x64.dll", "OPPOUSBAudioasio.dll", "OPPOUSBAudioasio_x64.dll",
        "custom.ini")
HERE = os.path.dirname(os.path.abspath(__file__))


def setup_bytes(path=None):
    if path:
        with open(path, "rb") as f:
            return f.read()
    import ssl
    # The file is checked against its SHA-256 below, so a certificate Windows' or Python's store cannot verify (OPPO
    # Japan's server sends an incomplete chain) is tried again without verification rather than given up.
    for url in URLS:
        for ctx in (None, ssl._create_unverified_context()):
            try:
                with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "OPPO-DAC-build"}),
                                            timeout=120, context=ctx) as r:
                    data = r.read()
                print("downloaded", url, "" if ctx is None else "(certificate not verified; the SHA-256 is)")
                return data
            except OSError as ex:
                print("not from", url, ex)
                if "CERTIFICATE_VERIFY_FAILED" not in str(ex):
                    break
    raise SystemExit("OPPO's driver setup could not be downloaded")


def main():
    data = setup_bytes(sys.argv[1] if len(sys.argv) > 1 else None)
    if hashlib.sha256(data).hexdigest() != SHA256:
        raise SystemExit("OPPO's driver setup is not the expected file (SHA-256)")
    # the archive follows the 7-Zip SFX configuration block
    cfg = data.find(b";!@InstallEnd@!")
    start = data.find(b"7z\xbc\xaf\x27\x1c", cfg)
    if cfg < 0 or start < 0:
        raise SystemExit("no 7-Zip archive in OPPO's driver setup")
    import io
    import py7zr
    out = os.path.join(HERE, "driver")
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    with py7zr.SevenZipFile(io.BytesIO(data[start:])) as z:
        names = z.getnames()
        missing = [n for n in KEEP if n not in names]
        if missing:
            raise SystemExit("not in OPPO's driver setup: %s" % missing)
        z.extract(out, targets=list(KEEP))
    print("driver files:", sorted(os.listdir(out)))


if __name__ == "__main__":
    main()
