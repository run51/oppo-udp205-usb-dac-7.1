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
    (0x7402e0, 4, "c_wgl_get_state"), (0x7402ec, 4, "c_wgl_insert (b x_wgl_insert 0x6bd1a0)"), (0x6bd1a0, 64, "x_wgl_insert"), (0x7a9998, 72, "a_am_get_active_app (t_g_am +0x120 / +0x128 + 17 i)"),
    # the Home tile: LEFT / RIGHT (the 8-byte jumps go there) and the key proc that calls them
    (0x950878, 0x138, "Home LEFT / RIGHT (0x950878 / 0x950920, their literals)"),
    (0x951580, 0x20, "Home key proc: LEFT / RIGHT calls"),
    # Oppo's Home layout and animations they drive, the images by column, the reset whose window we put back
    (0xa10014, 0x130, "Home images by column (background 0xa10014, highlight 0xa100ac; column 7: mc+0x2488 / 0x2480)"),
    (0xa10144, 0x71c, "Home layout, highlight, strip, raise / lower and wrap animations (0xa10144 .. 0xa10860)"),
    (0x9515f8, 0xc0, "Home reset (column 0, the highlight at 0, the window untouched)"),
    # tile 8's widgets: the local tiles' proc (OK / PLAY, tbb 0..6), the image and text updates, c_wgl_do_cmd's message
    (0xa02a68, 0x1a0, "local tiles' widget proc"), (0x969088, 0x3f0, "Home tile images and texts (tile 8: mc+0x2484, mc+0xd60)"),
    (0x6bfd10, 0x90, "c_wgl_do_cmd: proc(h, 0x10b, cmd, {p1, p2})"), (0x64cab4, 16, "text widget proc"),
    (0x6448f4, 16, "icon widget proc"), (0x6ae864, 0xf4, "image template from pt_image (w, h, d, type, size, data)"),
    # the tile's OK: what a tile's OK does first, the Config tile's action, a_amb_resume_app
    (0x9cc30c, 0x9c, "Home: a tile's OK, first"), (0x98f078, 0x1c, "Home: the Config tile's action"),
    (0x7aa5b0, 0x30, "a_amb_resume_app"),
    # the media centre: its registration (AMB record entries) and message handler; the input switch-back of its pause
    # (only with an HDMI input without signal: not the USB DAC) and the media-in code that sets that source byte
    (0x9516e0, 0xd8, "media centre's registration (init, pause, resume, message handler)"),
    (0x962f84, 0x40, "media centre's message handler"),
    (0x9584cc, 0xb0, "media centre's pause: input switch-back only when avinput's source byte is set"),
    (0x8e517c, 0x1a0, "media-in: source byte 1 only for an HDMI input without signal"),
    (0x8dbc20, 0x30, "avinput source byte get / set"),
    # Setup's resume calls its show (row 0 highlighted, the list focused); the menu's set-highlight (the row's preview)
    (0x823580, 0x30, "Setup's resume: its show at the end"), (0x840044, 0x60, "Setup's show: the row bytes reset"),
    (0x840508, 0x5c, "Setup's show: row 0 highlighted, the list focused"),
    (0x66bd10, 0x160, "wgl_menu: set highlight (the old preview destroyed, the new row's built)"),
    # the TV page: the image library (open, size, decode scaled into a surface, close), surfaces and templates on them,
    # their fill and destroy, as the media centre's now-playing cover does (0x7fa9a0, 0x99b0da); WGL's default proc and
    # focus; a_amb_pause_app (Setup's Exit); Setup's text widgets (font, colours, alignment) and a frame with its own proc
    (0x4fe440, 64, "x_img_fopen"), (0x4ffe58, 64, "x_img_get_dimension"), (0x5000b0, 64, "x_img_sync_load"),
    (0x4fe338, 64, "x_img_close"), (0x6fd568, 64, "surface create (w, h, mode)"), (0x6fe858, 64, "surface fill"),
    (0x6fcb4c, 32, "c_gl_obj_free"), (0x6aee84, 64, "image template on a surface"), (0x6aec74, 64, "a template's surface"),
    (0x6af05c, 64, "c_wgl_img_tpl_destroy"), (0x7fa9a0, 0x84, "now-playing cover template (the model)"),
    (0x99b0da, 0x1c0, "media centre's cover decode (the model)"), (0x7401dc, 4, "c_wgl_default_msg_proc"),
    (0x7402d8, 4, "c_wgl_get_focus"), (0x7aa5e0, 0x30, "a_amb_pause_app"),
    (0x82ab7e, 0x1a0, "Setup: a text widget (create, colours, font, note)"), (0x8361c4, 0x40, "Setup: a frame with its own proc"),
    (0x88bc68, 0x20, "Setup: a frame proc (keys as 0x103)"),
    # the TV page (patch 1.5): what WGL makes of our styles and commands, and Setup's key messages
    (0x64e570, 0x94, "text content: the style's size bits -> its text buffer (none 64 bytes, 0x80000 1 KiB)"),
    (0x64571c, 0x74, "icon content: style -> flags (style 2: no background)"),
    (0x6458c0, 0x14c, "icon paint: the background (none without one), then the foreground image by state"),
    (0x6463fc, 0xa8, "icon content: set image, 1 background / 2 foreground"),
    (0x823d40, 0x58, "Setup's WGL callback: a key posted to Setup as {0, 0x103 / 0x104 / 0x105, key, param}"),
    (0x824186, 0x70, "Setup message handler: key messages {0, 0x103 down / 0x104 up / 0x105 repeat, key}"),
    # images decoded whole into a scratch surface, then stretched into the template; PNG's decoder option and pixels
    (0x4e95f0, 64, "x_glib_surface_stretch_blt"), (0x4db944, 64, "x_glib_gpu_flush"),
    (0x4de4d4, 64, "x_glib_surface_lock"), (0x4de6bc, 64, "x_glib_surface_unlock"),
    (0x4dcdfc, 0x80, "surface lock info (mode, -, planes, then address, CPU address, -, -, pitch)"),
    (0x50c7c8, 0x30, "PNG decoder: info[0] & 8 -> info[8] (0 / 1 / 2) to the driver"),
    # probes: WGL's canvas list and fields; the media centre's resume setting the canvas to ARGB8888 1920 x 1080
    (0x6b79a0, 0x64, "_new_canvas: the canvas list (0x12b152c, next +0x1c), size +0x24 / +0x28, colour mode +0x2c"),
    (0x95edfa, 0x1a, "media centre's resume: x_wgl_set_canvas_colormode(canvas, plane, 0xc, 0, 1920, 1080)"),
    # the tile's OK puts the player on its USB audio input first: avinput_set_source_idx, the input now, IP control's
    # #SIS (the input names, the UDP-205 check) as the model
    (0xac6370, 0x114, "avinput_set_source_idx(n) (input 5: PB_MEDIA_IN_MENU_MSG to the playback app)"),
    (0xac6484, 0x14, "the input now: *0x19a93fc, 0..6"),
    (0xa7557e, 0xcc, "IP control #SIS: the input names, UDP-205 only for 3..5 (0x1342db8), avinput_set_source_idx"),
    # the server's exit: HOME to the USB input's screen, as IP control's key commands send keys
    (0xb7c984, 4, "x_iom_send_evt thunk"), (0x71410c, 64, "x_iom_send_evt(key, ms): key down, ms, key up"),
    (0xa7356c, 8, "IP control key commands: x_iom_send_evt(key, 200)"), (0xa7386c, 4, "#HOM's key: 0x8f002"),
    # the USB input's banner, hidden by the tile's OK until Setup is over it: the playback app's view (its root +0x18,
    # the display frame +0x1c, the banner's top / bottom bars +0x128 / +0x12c, children of +0x1c; the view 0x1348200),
    # the widgets the banner fills (children of the bars), the bars shown at init (their only visibility calls),
    # pb_start_audio_in_playback's pb_normal_display(1), its audio-in case, pb_normal_audio_in_display, the text
    # setters and the slide; the app's pause hiding its root and its resume showing it; the application manager
    # resuming an app only after the active one's pause has returned; WGL's lock
    (0x92d734, 0x12c, "playback view: root +0x18, display frame +0x1c, bars +0x128 / +0x12c"),
    (0x92da14, 0x10, "its literals: the view 0x1348200, the procs"),
    (0x92e1a6, 0x68a, "the banner's widgets: name +0xa18, format +0xa00, HDMI +0xa40 / +0xa44 in the bars"),
    (0x92b3a0, 0xb4, "normal frame init: display frame hidden, the bars shown"),
    (0x8e06c0, 0x240, "pb_start_audio_in_playback: ends with pb_normal_display(1)"),
    (0x8fe3c0, 0xde, "pb_normal_display: media type 0x19 -> pb_normal_audio_in_display"),
    (0x8f45ac, 0x114, "pb_normal_audio_in_display and its literals"),
    (0x8ecb58, 0x4b0, "the banner's text setters (0x8ecb58, 0x8ecd10, 0x8ecdbc, 0x8ecee0)"),
    (0x8ed3c0, 0x22c, "the bars' slide (c_wgl_move only)"),
    (0x8bd58e, 8, "the playback app's pause: its root hidden (0x8c04c0)"),
    (0x8dfda8, 4, "its resume (pb_resume): its root shown (0x8c0494)"),
    (0x8c0494, 0x48, "the root shown / hidden (c_wgl_set_visibility 0 / c_wgl_show 2)"),
    (0x7a8cb2, 0x226, "the AM's resume: the active app paused first, the resume sent and waited for, app on top"),
    (0x7a7500, 0x54, "the AM's pause of the active app: sent and waited for"),
    (0x6c00b4, 0x40, "x_wgl_set_visibility: WGL's lock first"), (0x6b6ec4, 0x24, "WGL's lock (semaphore *0x12b1544)"),
    # RETURN at Setup's top level after the server's "setup" (the page back): Setup's RETURN (the focus read at its
    # handler's entry, 0x824136) goes up one level (LEFT layer 0x4026c) only when the first- or second-level list under
    # the category list is focused, else the focused widget gets it; the two MC_GET_SUB helpers and the literals
    (0x8244e2, 0x38, "Setup's RETURN: LEFT layer only for the lists under the category list"),
    (0x8246b4, 0x24, "its literals: 0x9f003 .. Setup's globals 0x134512c"),
    (0x7abe08, 0x88, "the category list's first / second level (MC_GET_SUB 0x10003010 once / twice)"),
    # the boot message (patch 1.5.1): the media centre's name in the application manager (its registration, above,
    # copies it), its 1920 x 1080 frame mc+0x418 (child of mc+0x414, hidden at creation, the literal of the view
    # 0x13e0588) and the tile row mc+0x42c (child of mc+0x41c, a child of mc+0x418; its literal 0x13e09b4); the misc
    # view's tip popup frame 0x1344c74 (oppo-dv-mkv's boot message shows there) as created, and its literal
    (0xfb7ac3, 7, "the media centre's app name \"mediac\""),
    (0x96cb40, 0x5c, "Home: mc+0x418, the 1920 x 1080 frame, created (child of mc+0x414) and hidden"),
    (0x96cd18, 4, "its literal: the view 0x13e0588"),
    (0x96cf40, 0x24, "Home: mc+0x42c, the tile row, created as a child of mc+0x41c"), (0x96d02c, 4, "its literal 0x13e09b4"),
    (0x813cd0, 0x50, "misc view: the tip popup frame created into 0x1344c74"), (0x813dd0, 4, "its literal 0x1344c74"),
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
