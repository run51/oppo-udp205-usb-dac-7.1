#!/usr/bin/env python3
"""Builds the all-in-one release zip: OPPO's USB driver installer, OPPO's DFU tool set up for this firmware, the player
patch, and OPPO's 0118.

    tools/release_zip.py VERSION OPPO_PACKAGE OPPO_DRIVER OUT_DIR
    e.g. tools/release_zip.py 3.40 UDP-205_DFU_windows.zip oppo_usb_dac_DriverSetup_v3.34.0.exe dist

OPPO_PACKAGE is OPPO's public UDP-205 DFU package (https://dl.oppodigital.jp/firmware/UDP-205_DFU_windows.zip),
checked against its SHA-256. OPPO's files go into the zip unchanged; the DFU tool's XML of the update folder only has
its firmware entry pointed at this firmware. OPPO_DRIVER is OPPO Japan's USB driver installer 3.34.0
(https://dl.oppodigital.jp/driver/oppo_usb_dac_DriverSetup_v3.34.0.exe, the package Windows 10/11 accepts with Secure
Boot on), also checked against its SHA-256 and copied unchanged. Run from the repository root.
"""
import hashlib, os, sys, zipfile

OPPO_PACKAGE_SHA256 = "a1f00563b150e23f13dd4dfe61fa348bbe0ec782b0958696140dba9ad343ad1f"
OPPO_DRIVER_NAME = "oppo_usb_dac_DriverSetup_v3.34.0.exe"
OPPO_DRIVER_SHA256 = "6d7241b8c5b90e5951d5ce1c65ec0922226fd601990cac604cf6b5df6de5dacf"
OPPO_DIR = "UDP-205_USB_DAC _Firmware_USB-0118/"
OPPO_ENTRY = b'<Firmware  MajorVersion="1" MinorVersion="18">fw_udp205_dac_build0118.bin</Firmware>'

def main(version, package, driver, out_dir):
    major, minor = version.split(".")
    fw_name = "oppo205_xmos_mch_%02d%s.bin" % (int(major), minor)
    fw = open(os.path.join("firmware", fw_name), "rb").read()

    pkg = open(package, "rb").read()
    if hashlib.sha256(pkg).hexdigest() != OPPO_PACKAGE_SHA256:
        sys.exit("%s is not OPPO's UDP-205 DFU package (SHA-256 differs)" % package)
    driver_exe = open(driver, "rb").read()
    if hashlib.sha256(driver_exe).hexdigest() != OPPO_DRIVER_SHA256:
        sys.exit("%s is not OPPO Japan's USB driver installer 3.34.0 (SHA-256 differs)" % driver)
    with zipfile.ZipFile(package) as z:
        exe = z.read(OPPO_DIR + "OPPOUSBAudioDfu.exe")
        xml = z.read(OPPO_DIR + "OPPOUSBAudioDfu.xml")
        oppo_fw = z.read(OPPO_DIR + "fw_udp205_dac_build0118.bin")
    if xml.count(OPPO_ENTRY) != 1:
        sys.exit("firmware entry of the 22D9:0461 device not found once in OPPO's XML")
    new_entry = b'<Firmware  MajorVersion="%s" MinorVersion="%s">%s</Firmware>' % (
        major.encode(), minor.encode(), fw_name.encode())
    new_xml = xml.replace(OPPO_ENTRY, new_entry)

    readme = open("release/README.txt", "rb").read().replace(b"@VERSION@", version.encode())
    readme = readme.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")   # Windows line ends

    top = "OPPO-UDP205-USB-DAC-7.1-v%s/" % version
    files = [  # (path in the zip, data, executable)
        ("README.txt", readme, False),
        ("0-USB-driver (Windows)/" + OPPO_DRIVER_NAME, driver_exe, False),
        ("1-Firmware-update (Windows)/OPPOUSBAudioDfu.exe", exe, False),
        ("1-Firmware-update (Windows)/OPPOUSBAudioDfu.xml", new_xml, False),
        ("1-Firmware-update (Windows)/" + fw_name, fw, False),
    ]
    src = "player/AutoScript"
    for root, dirs, names in sorted(os.walk(src)):
        dirs.sort()
        for n in sorted(names):
            p = os.path.join(root, n)
            files.append(("2-Player-patch (USB stick)/AutoScript/" + os.path.relpath(p, src).replace(os.sep, "/"),
                          open(p, "rb").read(), n.endswith(".sh") or n in ("bdpprog", "vidinfo", "dlnaiso")))
    files += [
        ("Revert-to-OPPO-0118/OPPOUSBAudioDfu.exe", exe, False),
        ("Revert-to-OPPO-0118/OPPOUSBAudioDfu.xml", xml, False),
        ("Revert-to-OPPO-0118/fw_udp205_dac_build0118.bin", oppo_fw, False),
    ]

    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, "OPPO-UDP205-USB-DAC-7.1-v%s.zip" % version)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data, exe_bit in files:
            info = zipfile.ZipInfo(top + name, date_time=(2026, 1, 1, 0, 0, 0))
            info.external_attr = (0o100755 if exe_bit else 0o100644) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, data)
    print(out)

if __name__ == "__main__":
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    main(*sys.argv[1:])
