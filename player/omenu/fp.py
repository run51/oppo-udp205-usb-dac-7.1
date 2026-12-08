#!/usr/bin/env python3
# Fingerprints of the player program places the OPPO Music menu uses (file offset:length:md5, as omenu.sh checks
# them against /proc/<pid>/exe). Run with python3 -I (the program file is not ours):
#   python3 -I fp.py make  bdpprog.1      print the list for omenu.sh (the RU 65-0131 jailbreak program)
#   python3 -I fp.py make-dlna bdpprog.1  print the list for dlna.sh (the DLNA disc images hook, player/dlna)
#   python3 -I fp.py make-model bdpprog.1 print the list for model.sh (UDP-203 or UDP-205)
#   python3 -I fp.py check bdpprog.1      check omenu.sh's, dlna.sh's and model.sh's lists against a program file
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
    # OMUSIC (omapp.h, only with omusic-app.on): registration (its record checks, the sync request and its reply, the
    # AM's op 5, start and resume that read the record, its system-key event calling +0xd0, app_mngr's own record),
    # remove from stack; the AEE (app object: +0x72 handles from the quota, +0xa0 the name; the handle grab and its low
    # mark; the app loop calling our five callbacks); x_thread_create and its trampoline; the UI app's init calls
    # (WGL client, delay tolerance, screen, plane, reorder, canvas, colour mode, dispatch) and AUD_MENU's (the model)
    (0x7aa450, 0x128, "a_amb_register_app: the record's checks, op 5 sync"),
    (0x7aa1e4, 0x7c, "amb_send_request: c_app_send_msg to app_mngr (0x13418dc), sync wait"),
    (0x7aa292, 0x36, "amb reply nfy: ok / fail codes"), (0x7aa640, 0x26, "a_amb_remove_app_from_stack (op 0x12)"),
    (0x7aa1bc, 0x22, "AMB: record by name (list head 0x13418d8)"),
    (0x7a7798, 0x1aa, "_am_start_app: record fields -> AEE descriptor (+0x6a raised to 0x18), c_app_start"),
    (0x7a8b78, 0x80, "_am_resume_app: name lookup (+0x118, +0x128 + 17 i), +0xcc only if set"),
    (0x7a9ea4, 0x8e, "app_mngr's record: name app_mngr, handles 0x20"),
    (0x7a7f50, 0x40, "_am_system_key_event: the active app's +0xd0 (0x7a7f6a), 0 = consumed"),
    (0x6dd960, 0xa0, "AEE app object (0xb8): +0x70 / +0x72 / +0x74 from the quotas, +0x80.. copies"),
    (0x6ddcc8, 0x88, "aee_grab_handle_resource: +0x72 handles left, +0x92 low mark"),
    (0xb6b650, 0x90, "c_app_start: one handle from the calling AEE"),
    (0xb6b1cc, 0x60, "AEE: queue of max message size + 0x14, message count non-zero"),
    (0xb6aeb0, 0x2c4, "app_main_loop: init(name, h), exit, pause, resume, process_msg(h, type, data, len, paused)"),
    (0x77ee9c, 0x100, "x_thread_create: arguments, stack, priority"), (0x77ea80, 0xbc, "thread trampoline: entry(arg or 0)"),
    (0x7402f4, 0xc0, "c_wgl_register"), (0x6bc928, 0x40, "x_wgl_register"),
    (0x7404bc, 4, "c_wgl_set_delay_tolerance (b 0x6bef9c)"), (0x6bef9c, 0x40, "x_wgl_set_delay_tolerance"),
    (0x740234, 4, "c_wgl_dispatch_event (b 0x6bf7cc)"), (0x6bf7cc, 0x40, "x_wgl_dispatch_event"),
    (0x740240, 4, "c_wgl_get_canvas (b 0x6ba9e4)"), (0x6ba9e4, 0x40, "x_wgl_get_canvas"),
    (0x7404b0, 4, "c_wgl_set_canvas_colormode (b 0x6be718)"), (0x6be718, 0x40, "x_wgl_set_canvas_colormode"),
    (0x6fcb68, 0x78, "c_gl_screen_open"), (0x6fcbf0, 0x70, "c_gl_plane_open"),
    (0x6fcc64, 4, "c_gl_plane_reorder (b 0x4d14e8)"), (0x4d14e8, 8, "x_gl_plane_reorder: returns 0"),
    (0xa8dd3c, 0xa2, "AUD_MENU's registration (the model record)"), (0xa8d2cc, 0xb0, "AUD_MENU's init (the model)"),
    (0xa8d888, 0x2e, "AUD_MENU's WGL callback: 0x103..0x105 posted"),
    (0xa55288, 0x100, "scrn_svr_msg_proc: 0x10240 {4, 8} (0xf0 bytes) to the active app"),
    (0x643ce0, 0x40, "frame content command: colour target 1 = background"),
    # stock now-playing (flag file stock-nowplaying): the playback app's registration (its AMB record's five callbacks),
    # its init storing its handle (0x134814c), its message handler (keys {0, 0x103..0x105, key}, the UI state word, the
    # 0x10240 / broadcast paths), the current media type, Roon's flag getter; the ID3V2 view's model sequence (Roon's
    # show / exit page 0x949f0c / 0x949fe4) and every function it and the patch call: the text setter, the image from
    # memory, show / hide, the file item, the list clear, the buffering icon, the time / progress / play state helpers,
    # the id3 picture's free and the allocator pair, the screen saver message, the front display command; the audio
    # input's key procs (the keys that only show "forbidden" there)
    (0x8be484, 0xa6, "playback_app_register: init 0x8bdffd, exit, pause, resume, message handler 0x8bd715"),
    (0x8be52c, 0x2c, "playback_app_register's literals: init, exit, pause, resume, message handler (0x8be534..0x8be544)"),
    # (1.5.3) the way to the playback app's thread argument copy by pointers (aee_copy_find): x_app_start's 0x34-byte
    # argument, aee_app_thread_create (object +0x04 handle, the copy, the thread's argument, record into +0x14), the
    # queue at +0x10, the AEE thread entry, x_thread_create's record (argument at +0x80, stored into *handle)
    (0xb6b22c, 0x174, "x_app_start: the argument (five callbacks, queue, buffer, size, name), size 0x34, the call"),
    (0x6dda00, 0x164, "aee_app_thread_create: +0x04 handle, malloc + copy of the argument, {object, handle, main, copy}"),
    (0x6de498, 0x8c, "the AEE object's queue +0x10: read (c_app_send_msg's) and set (x_app_start)"),
    (0x6dd524, 0x98, "AEE thread entry: main(handle, copy), the copy freed when the thread ends"),
    (0x77f0a0, 0x50, "x_thread_create: the thread list, the record stored into *handle"),
    (0x77f1e0, 0x14, "x_thread_create: the argument copied to record + 0x80"),
    (0x8bdffc, 0x1e8, "playback_app_init: its handle stored at 0x134814c"),
    (0x8bd714, 0x710, "pb_app_process_msg: keys {0, 0x103..0x105, key}, g_pb_ui_state (word), 0x10240, broadcasts"),
    (0x910620, 0x30, "pb_get_cur_media_type"), (0x9495d4, 0x8, "Roon's now-playing flag getter (0x134e509)"),
    (0x949f0c, 0x10c, "playback_roon_turn_to_nowplaying_page / _exit_nowplaying_page (the model) and literals"),
    (0x949874, 0x5a0, "Roon's progress, elapsed, total time, play state, playing, paused (0x949874 .. 0x949e14)"),
    (0x949e5c, 0x50, "Roon's cover into the id3 picture (free, x_mem_alloc, copy)"),
    (0x8f6900, 0x3c4, "pb_normal_id3v2_set_text_roon (cap 103, is_w2s, row counter 0x19afa6c, rows 0x1a9c5b4)"),
    (0x8f7ae8, 0x2a0, "pb_normal_id3v2_set_image (JPEG / PNG from 0x19afa60 / 64, 636 x 636)"),
    (0x8f6804, 0xa, "pb_id3v2_view_set_visible"), (0x912d84, 0xbe, "id3v2_view_show / id3v2_view_hide"),
    (0x8fae48, 0x9a, "pb_id3v2_show_file_item"), (0x8f06a8, 0x86, "the detail list cleared"),
    (0x8f6680, 0xda, "pb_normal_dmr_music_buffering_icon_show"),
    (0xaf0b10, 0x2c, "pb_aud_normal_free_id3v2_info (x_mem_free, 0x19afa60 / 64 cleared)"),
    (0x780d78, 0x18, "x_mem_alloc / x_mem_free (ARM)"),
    (0x8dc234, 0x5c, "dmr_active_scrn_svr: 0x101c0 / 0x101c1 to scrn_svr"),
    (0x7dd4c4, 0x40, "a_vfdmg_set_command"),
    (0xb1c324, 0x44, "pb_aud_in_key_dispatch_proc"), (0xb41328, 0x14c, "pb_aud_in_normal_key_proc"),
    (0xaf48c6, 0xa, "the audio playback state word 0x19afa74 (2: Roon's elapsed update skipped), its getter"),
    # the boot message (patch 1.5.1): the media centre's name in the application manager (its registration, above,
    # copies it), its 1920 x 1080 frame mc+0x418 (child of mc+0x414, hidden at creation, the literal of the view
    # 0x13e0588) and the tile row mc+0x42c (child of mc+0x41c, a child of mc+0x418; its literal 0x13e09b4); the misc
    # view's tip popup frame 0x1344c74 (oppo-dv-mkv's boot message shows there) as created, and its literal
    (0xfb7ac3, 7, "the media centre's app name \"mediac\""),
    (0x96cb40, 0x5c, "Home: mc+0x418, the 1920 x 1080 frame, created (child of mc+0x414) and hidden"),
    (0x96cd18, 4, "its literal: the view 0x13e0588"),
    (0x96cf40, 0x24, "Home: mc+0x42c, the tile row, created as a child of mc+0x41c"), (0x96d02c, 4, "its literal 0x13e09b4"),
    (0x813cd0, 0x50, "misc view: the tip popup frame created into 0x1344c74"), (0x813dd0, 4, "its literal 0x1344c74"),
    # the TV page in OMUSIC (patch 1.5.5): the system tick the keys carry and its period (key_stale copies the
    # tolerance rule of x_wgl_dispatch_event, fingerprinted whole); a_amb_resume_app / a_amb_pause_app's common
    # request (no wait: callable from OMUSIC's and Setup's own threads); _am_pause_app taking the app off the stack
    # first (wherever it is: oma_reopen's older entry) and that removal
    (0x780af4, 0x74, "x_os_get_sys_tick (ARM): CLOCK_MONOTONIC in periods of 0x1309b24"),
    (0x780b68, 0x10, "x_os_get_sys_tick_period (ARM)"),
    (0x6bf7cc, 0x308, "x_wgl_dispatch_event: 0x103 / 0x105 older than the client's tolerance (+0x28) dropped"),
    (0x7aa268, 0x2a, "amb_send_app_request (resume 2 / pause 3, no wait)"),
    (0x7a8fc4, 0x1b2, "_am_pause_app: 0x7a722c first (stack mode 0), then the pause"),
    (0x7a722c, 0x66, "the AM's stack: the first entry of an app taken off"),
    # 1.5.6: the switch to the USB input under OMUSIC's page: the playback app asks the AM to resume "playback" (async)
    # before it draws the input's screen, so OMUSIC's pause comes first (omapp.h oma_back)
    (0x8e18c8, 0x60, "pb_start_media_in_playback(idx): idx != 0 resumes \"playback\" first"),
    # 1.5.18: the saver woken by its own key path (omcore.h RQ_WK2_MS) and the wake's snapshots: the IOM key callback
    # (timer 3 stopped, 100 ms, 0x101c2), the saver's post, its timers' stop / start (handles 0x166a654 .. 65c, bytes
    # 0x166a66b / 66c, timer 3's period 0x12514b0) and callback 0xa557ad, its pause callback (0x166a669 cleared first),
    # x_thread_delay's start (ARM), the AM's auto-resume (root +0x11c, stack +0x554, depth +0x5f8, mode +0x54c) and
    # x_app_pause (the pause op into the app's queue)
    (0xa54d90, 0xf4, "_scrn_svr_iom_nfy_fct: active 0x166a669 -> 0xa54ce8(3), c_thread_delay(100), 0xa5412c(0x101c2)"),
    (0xa5412c, 0x38, "the saver's post: c_app_send_msg(0x166a64c, msg, data, len) if registered (0x166a668)"),
    (0xa54ce8, 0xa8, "the saver's timer stop (1: 0x166a654 / 66b, 2: 658 / 66c, 3: 65c)"),
    (0xa54aac, 0xcc, "the saver's timer start (3: 0x166a65c, every 0x12514b0 ms, mode 2, cb 0xa557ad, arg 3)"),
    (0xa557ac, 0x6c, "the saver's timers' callback (3: the sweep's step message)"),
    (0xa53c94, 0x1a8, "scrn_svr_app_pause: 0x166a669 cleared, views restored, -1 on a failure"),
    (0x7a8f00, 0xc4, "the AM's auto-resume after a pause: the stack's top (+0x554, +0x5f8) or the root (+0x11c)"),
    (0xb6b3d0, 0x24, "x_app_pause: the pause op into the app's queue (x_msg_q_send)"),
    # the model (UDP-203 port): g_model 0x1342db8 (MODEL in omenu.c) written once by model_read_from_mcu (MCU byte, 0
    # when /dev/i2c fails); the page hides its UDP-205 rows and asks the XMOS only when (g_model & ~2) == 1, as
    # setup_menu_06_select does before i4GetXu216FwVersion
    (0x7de424, 0x8a, "model_read_from_mcu: g_model 0x1342db8 = MCU {0x0e, 3} answer byte 3, 0 on failure"),
    (0x85f9b6, 0x26, "setup_menu_06_select: (g_model & ~2) == 1 (ldr 0x85fbac, bic, cmp, bne), then bl i4GetXu216FwVersion"),
    (0x85fbac, 4, "its literal: g_model 0x1342db8"),
    # the Emby tile (emby.conf: Favourites, column 6, replaced; omenu.c fav_install): the inline creation of the tiles
    # mc+0x44c and mc+0x458 in _mc_widget_init 0x96ca20 (proc r8 = r7 = 0xa02a69 from 0x96d7e2, kept to 0x96d8f4; tile 6:
    # rect 1603,45,1913,385 in sp+176, 0x3c6 / 0x601 under the strip mc+0x430, handle out to mc+0x458, blx
    # c_wgl_create_widget at 0x96d906) and its literals (the proc, mc+0x44c, the view); Favourites' icon mc+0xd3c and
    # text mc+0xd5c made under mc+0x458 (with their literals); the highlight layer's update by column (case 6: its icon
    # mc+0xd1c from the slot mc+0x204c, the text osdmsg 0x6e7c)
    (0x96d7de, 0x12c, "Home: tiles mc+0x44c / mc+0x458 created (proc 0xa02a69 in r8, tile 6 rect 1603..1913)"),
    (0x96d980, 0xc, "their literals: 0xa02a69, 0x13e09d4 (mc+0x44c), the view 0x13e0588"),
    (0x96a474, 0xa0, "Home: Favourites' icon mc+0xd3c (0x3c4 / 0x201) created under mc+0x458"),
    (0x9fec4, 0x1b8, "Home: Favourites' text mc+0xd5c (0x3c5 / 0x401) created under mc+0x458"),
    (0xa08aa4, 0x590, "_oppo_handle_before_slide_home_hlt: case 6 icon slot mc+0x204c, text 0x6e7c (with literals)"),
]

# the model (model.sh, the UDP-203 port): g_model's writer, OPPO's own test of it, Setup's category list (built after
# am_register_all_apps 0x7a66d8 has called model_read_from_mcu: model.sh's readiness word 0x126af08)
MODEL_PLACES = [
    (0x7de424, 0x8a, "model_read_from_mcu: g_model 0x1342db8 = MCU {0x0e, 3} answer byte 3, 0 on failure"),
    (0xa7557e, 0xcc, "IP control #SIS: the input names, UDP-205 only for 3..5 (0x1342db8), avinput_set_source_idx"),
    (0x126aed4, 252, "category list descriptor and items (0x126af08: Setup's list built)"),
]

# DLNA disc images (dlna.sh, player/dlna/omdlna.c): the loader stub's import, then oppo-dv-mkv dmrhook.sh's
# fingerprints (int-2.2, the same 14 places; there given as file offsets)
DLNA_PLACES = [
    (0x31444, 12, "nanosleep PLT entry (GOT 0x11d8b44, the loader stub)"),
    (0x77f2a8, 168, "x_thread_delay (the only nanosleep caller)"),
    (0x306f8, 8808, "PLT: access 0x306f8, pthread_create 0x3105c, printf 0x316e0, ipcd_exec 0x31d60, pthread_detach 0x32894, usleep 0x3294c"),
    (0x13a920, 64, "c_pbmg_pbc_stt_get"), (0x237a0c, 64, "c_pbmg_time_info_get"),
    (0x71410c, 64, "remote key as IP control sends it"), (0x7de00c, 64, "IP control QPL: PLAY vs DISC MENU"),
    (0x9105c4, 64, "current playback-manager handle"), (0xc0200c, 64, "DMR library: player callback (gpf_dmrCallback 0x134e418)"),
    (0xc067d4, 64, "DMR library: state string setter"),
    (0x944484, 64, "pb_oppo_dlna_player_start_msg_process (site, its stock bytes)"),
    (0x946318, 64, "lu_dmr_player_msg_cb (site, its stock bytes)"),
    (0xc04500, 3328, "DLNA browser: item classifier (0xc045cc / d4, literals 0xc04628 / 30) and name (0xc04fea, 0xc05110)"),
    (0x1c003f4, 284, "jailbreak play_by_index (beq 0x1c004ac)"), (0x1c02d78, 64, "jailbreak bd_play_ISO_and_file"),
    (0x8fce70, 64, "time search (IP control SRH T)"),
]

def fo(a):   # file offset: .text1 (0x1c00000..0x1c08000) is at 0x1278000, the rest at address - 0x8000
    return a - 0x1c00000 + 0x1278000 if 0x1c00000 <= a < 0x1c08000 else a - 0x8000

def phdrs(data):   # the ELF header and program headers: the segments, so the .bss end (0x1b0ebd0)
    phoff, = struct.unpack_from("<I", data, 0x1c)
    phentsize, phnum = struct.unpack_from("<HH", data, 0x2a)
    return 0, phoff + phentsize * phnum

def md5(data, off, n): return hashlib.md5(data[off:off + n]).hexdigest()

def make(data, places=None):
    out = []
    o, n = phdrs(data); out.append("0x%x:%d:%s" % (o, n, md5(data, o, n)))
    for a, n, _ in (PLACES if places is None else places): out.append("0x%x:%d:%s" % (fo(a), n, md5(data, fo(a), n)))
    return out

if __name__ == "__main__":
    cmd, prog = sys.argv[1], sys.argv[2]
    data = open(prog, "rb").read()
    if cmd in ("make", "make-dlna", "make-model"):
        fps = make(data, {"make-dlna": DLNA_PLACES, "make-model": MODEL_PLACES}.get(cmd))
        print("\n".join(" ".join(fps[i:i + 2]) for i in range(0, len(fps), 2)))
    elif cmd == "check":
        rc = 0
        for script, places in (("omenu.sh", PLACES), ("dlna.sh", DLNA_PLACES), ("model.sh", MODEL_PLACES)):
            sh = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../AutoScript/oppo-dac71/" + script)).read()
            fps = re.search(r'FPS="([^"]*)"', sh).group(1).split()
            bad = [f for f in fps if md5(data, int(f.split(":")[0], 16), int(f.split(":")[1])) != f.split(":")[2]]
            stale = sorted(set(make(data, places)) ^ set(fps))   # the script's list is the one this file makes
            print("%s: %s: %d fingerprints, %d differ %s%s" % (prog, script, len(fps), len(bad), " ".join(bad),
                  " (not the list fp.py makes: regenerate it)" if stale else ""))
            rc |= 1 if bad or stale else 0
        sys.exit(rc)
