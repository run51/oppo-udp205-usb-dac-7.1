#!/usr/bin/env python3
# Fingerprints of the player program places the OPPO Music menu uses (file offset:length:md5, as omenu.sh checks
# them against /proc/<pid>/exe). Run with python3 -I (the program file is not ours):
#   python3 -I fp.py make  bdpprog.1      print the list for omenu.sh (the RU 65-0131 jailbreak program)
#   python3 -I fp.py check bdpprog.1      check omenu.sh's list against a program file
import hashlib, os, re, struct, sys

# (virtual address, length, what): text and data are at file offset = address - 0x8000 in this program
PLACES = [
    # from oppo-dv-mkv's Setup > Extras page (xtmenu.sh v2.4.3, the same places), without its usleep PLT entry
    (0x740230, 4, "c_wgl_do_cmd"), (0x7404cc, 4, "c_wgl_set_visibility"), (0x7402f0, 4, "c_wgl_move"),
    (0x7403c8, 4, "c_wgl_repaint"), (0x7404d0, 4, "c_wgl_show"), (0x7404c0, 4, "c_wgl_set_focus"),
    (0x635de8, 4, "c_uc_w2s_strlen"), (0xb6b6ec, 4, "c_app_send_msg"),
    (0x66e08c, 560, "menu_reg_cb_entries"), (0x667e8c, 64, "menu callback lookup"),
    (0x66b6c8, 24, "wgl_menu"), (0x66cd88, 48, "wgl_menu item insert"),
    (0x6aecb4, 64, "c_wgl_img_tpl_create"), (0x6bbfd0, 64, "widget rect"),
    (0x784c48, 64, "handle_get_obj"), (0x784ccc, 64, "handle_get_type_obj"),
    (0x83f01c, 64, "Setup: hide decorations"), (0x83f78c, 64, "Setup: category lines"),
    (0x88adac, 108, "Setup: front display text"), (0x840580, 2064, "id_menu_setup callbacks, box reset"),
    (0x824120, 96, "Setup message handler"), (0x8239a8, 128, "Setup app record function"),
    (0x823dd0, 160, "Setup"), (0x3f260, 144, "Setup DOWN key layer"), (0x3f880, 128, "Setup UP key layer"),
    (0x8404f0, 80, "Setup show (box reset)"), (0x7e72d8, 60, "Setup"), (0x82a4ee, 144, "Setup category list creation"),
    (0x82a582, 272, "Setup category box creation"), (0xae73b0, 56, "Setup"),
    (0x126aed4, 252, "category list descriptor and items"), (0x126ad20, 216, "Playback Setup page descriptor"),
    (0x12692a0, 216, "Auto Play option list descriptor"), (0x12552a4, 56, "id_menu_setup callback table"),
    (0x823cf8, 44, "Setup: post a private message"), (0x8240bc, 52, "Setup: move the highlight bar"),
    # ours
    (0x31444, 12, "nanosleep PLT entry (GOT 0x11d8b44)"), (0x77f2a8, 168, "x_thread_delay (the only nanosleep caller)"),
    (0x7400d8, 4, "c_wgl_create_widget"), (0x82baca, 202, "Setup: category line creation (G+0xfc4, 0x10000803)"),
    (0x7b896c, 88, "i4GetXu216FwVersion"), (0x7d006c, 32, "driver ioctl wrapper"), (0x8231b4, 64, "Setup app record function"),
    # the page's refresh: the player's timers, widget state, the application manager's app on top
    (0x7802f4, 60, "x_timer_create"), (0x780330, 272, "x_timer_start (mode 1 once / 2 again, cb and arg at +0x18 / +0x1c)"),
    (0x7805c4, 64, "x_timer_stop"), (0x780148, 60, "timer thread: lock released, then cb(timer, arg)"),
    (0x7402e0, 4, "c_wgl_get_state"), (0x7a9998, 72, "a_am_get_active_app (t_g_am +0x120 / +0x128 + 17 i)"),
]

def phdrs(data):   # the ELF header and program headers: the segments, so the .bss end (0x1b0ebd0)
    phoff, = struct.unpack_from("<I", data, 0x1c)
    phentsize, phnum = struct.unpack_from("<HH", data, 0x2a)
    return 0, phoff + phentsize * phnum

def md5(data, off, n): return hashlib.md5(data[off:off + n]).hexdigest()

def make(data):
    out = []
    o, n = phdrs(data); out.append("0x%x:%d:%s" % (o, n, md5(data, o, n)))
    for a, n, _ in PLACES: out.append("0x%x:%d:%s" % (a - 0x8000, n, md5(data, a - 0x8000, n)))
    return out

if __name__ == "__main__":
    cmd, prog = sys.argv[1], sys.argv[2]
    data = open(prog, "rb").read()
    if cmd == "make":
        fps = make(data)
        print("\n".join(" ".join(fps[i:i + 2]) for i in range(0, len(fps), 2)))
    elif cmd == "check":
        sh = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../AutoScript/oppo-dac71/omenu.sh")).read()
        fps = re.search(r'FPS="([^"]*)"', sh).group(1).split()
        bad = [f for f in fps if md5(data, int(f.split(":")[0], 16), int(f.split(":")[1])) != f.split(":")[2]]
        print("%s: %d fingerprints, %d differ %s" % (prog, len(fps), len(bad), " ".join(bad)))
        sys.exit(1 if bad else 0)
