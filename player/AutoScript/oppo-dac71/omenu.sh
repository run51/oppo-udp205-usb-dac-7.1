#!/bin/sh
# OPPO UDP-205 player patch: its own category in the player's Setup menu (RAM only), named after menu.conf
# (app=music: "OPPO Music", installed by OPPO USB Music; app=dac or none: "USB DAC 7.1"; label=... overrides).
# With app=music it also puts an 8th tile, "OPPO Music", on the Home menu (after Favourites; OK opens Setup on the
# category), unless tile.off is there. With emby.conf (EMBY=<Emby.Oppo's URL>), the Favourites tile becomes "Emby"
# (tile-emby.png; OK opens the TV page with the Emby server as its source; a film started there opens it again at its
# stop); remove emby.conf for Favourites back.
# With bootmsg.off absent (Setup row "Boot Message"), a short message in the middle of the Home menu at start-up
# ("OPPO Music · patch <version>"), when the helper asks for it (dac71.sh, after oppo-dv-mkv's own boot message).
# With omusic-app.on (off by default; for supervised tries), OPPO Music is also registered as an application of the
# player's own, OMUSIC, and the tile's OK opens it instead: the same TV page, in OMUSIC's own thread and screen. With
# the flag file stock-nowplaying (off by default), the player's own music page (the playback app's ID3V2 view) is shown
# over the USB DAC input's screen with what OPPO USB Music plays; removing the file hides it within a second and the
# next start does not hook anything for it. The two flags are independent.
# usage: sh omenu.sh on | off | status | check | tile on | tile off | app on | app off | bootmsg
#   on      load it now (dac71.sh does at every start, unless menu.off is there); removes menu.off
#   off     from the next start on, no row (creates menu.off; the row in memory stays until then)
#   status  what the loaded menu says (status 2 = on; tile 2 = the Home tile on, 0 = not wanted)
#   check   is the running player program one the menu knows (reads only the program file)
#   tile on | tile off   the Home tile from the next start on, or not (removes / creates tile.off)
#   app on | app off     the OMUSIC application from the next start on, or not (creates / removes omusic-app.on)
#   spectrum on | off    the spectrum (patch 1.5.10, real levels since 1.5.13): level bars in the scene's "spectrum"
#                        box of OMUSIC's page, from the page's next open on, no restart needed (creates / removes
#                        spectrum-test.on; off by default)
#   saverhold on | off   (patch 1.5.15) no screen saver while a track plays in OMUSIC (default), or the saver as
#                        before (creates / removes saver-hold.off)
#   spectrum fake | real the levels OPPO USB Music sends by UDP (port 47281; the default), or a fake pattern for tests
#                        (creates / removes spectrum-fake.on)
#   bootmsg the loaded menu shows its boot message now (once the Home menu is up, for 5 s; only once per start)
# How: a 172-byte loader stub goes to the unused end of the player program's .bss page (0x1b0ec00); while a request is
# pending, the program's nanosleep import (GOT 0x11d8b44, called only by x_thread_delay) points at it, and the first
# thread that comes through maps 192 KiB RWX at 0x1b40000 (to 0x1b70000: 64 KiB stay free before oppo-dv-mkv's
# 0x1b80000; refused, nothing loaded, when any of it is in use or mmap puts it elsewhere) and runs the menu's init; the
# slot is put back right after.
# The init only hooks Setup's message handler and sends Setup a message: the row goes in in Setup's own thread
# (with the Home tile: also the media centre's message handler and a message to it, for the tile in its thread).
# With oppo-dv-mkv's Setup > Extras page installed, the menu waits for it first and goes after it (Extras's own code
# refuses to load after anything else): its row before Exit, Exit below the 8 visible rows. Nothing here uses
# oppo-dv-mkv's places (its usleep hook, its .text1 stubs, its regions from 0x1b80000 up).
# RU 65-0131 player program and its jailbreak copies (RU and USA jailbreak): every place used is checked first.
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
case "$0" in */*) D=${0%/*} ;; *) D=. ;; esac; D=$(cd "$D" && pwd)
CMD=$1; PROC=${OMENU_PROC:-/proc}; UB=${OMENU_UBI:-/mnt/ubi_boot}; LIMIT=${OMENU_WAIT:-240}
LBIN=${OMENU_LBIN:-$D/omload.bin}; MBIN=${OMENU_MBIN:-$D/omenu.bin}
XL=$((0x1b0ec00)); XLEND=$((0x1b0f000)); XM=$((0x1b40000)); XMLEN=$((0x30000)); GOT=$((0x11d8b44))
XT=$((0x1b80000)); XTLEN=$((0x10000)); DV=$UB/oppo-dv-mkv
# fingerprints (file offset:length:md5 of the running program; player/omenu/fp.py): the ELF and program headers
# (the .bss end), the WGL / app calls used, the menu library, Setup's category list (creation, descriptor, callbacks
# and their table, its lines), its message handler and app record, Oppo's UP/DOWN row handling and the box reset,
# the Playback page and Auto Play list (reused), the bar moves, the nanosleep PLT entry and x_thread_delay,
# c_wgl_create_widget, the XMOS firmware query and its ioctl wrapper (and, for the UDP-203, g_model's writer and Setup's own
# model test before that query), the player's timers (create, start, stop,
# the thread's callback call), c_wgl_get_state and the application manager's "app on top"; for the Home tile: Oppo's
# Home LEFT / RIGHT and its key proc, layout, animations, images by column and reset, the local tiles' proc, the tile
# image / text updates, c_wgl_do_cmd's message, the text / icon procs, image templates from a PNG, a tile's OK and
# the Config tile's action, a_amb_resume_app, the media centre's registration, message handler and pause (its input
# switch-back), the media-in source byte, Setup's resume and show, the menu's set-highlight; for the TV page: the
# image library (open, size, decode, close), surfaces and image templates on them, WGL's default proc and focus,
# a_amb_pause_app, Setup's text widgets and frames with their own proc, what WGL makes of a text's size bits and of an
# icon's foreground / background images, Setup's key messages, the graphics engine's stretch, flush and surface
# lock, the PNG decoder's option, WGL's canvas list and the media centre's canvas mode; the input switch
# (avinput_set_source_idx, the input now, IP control's #SIS), a remote key as IP control sends it (#HOM); the USB
# input's banner, hidden by the tile's OK until Setup is over it (the playback app's view, its frames and widgets,
# their init, the audio-in display and its text setters and slide, the app's pause and resume of its root, the
# application manager's pause before a resume, WGL's lock); RETURN at Setup's top level (its LEFT layer, the lists
# under the category list); for the boot message: the media centre's app name, its full-screen frame and tile row as
# created, the misc view's tip popup frame (where oppo-dv-mkv's boot message shows) as created; for OMUSIC (only with omusic-app.on): the registration and
# its checks, the AMB request, the AM's start, resume, system keys and its own record, remove from stack, the AEE app
# object and handle grab (the budget read), the app loop, x_thread_create, the UI app's init calls (WGL client, delay
# tolerance, screen, plane, reorder, canvas, colour mode, dispatch), AUD_MENU's record, init and WGL callback (the
# model), the screen saver's message to the active app, a frame's background colour; for the stock now-playing page
# (used only with the flag file stock-nowplaying, checked always): the playback app's registration, init and message
# handler and its literals, the AEE app thread's creation (x_app_start's argument, the AEE object, the OSAI thread
# record, the argument copy, the thread entry: the copy found by pointers), the current media type, Roon's flag,
# Roon's now-playing show / exit (the model) and the ID3V2 view functions they and the patch call, the id3 picture's
# free and the allocator, the screen saver message, the front display command, the audio input's key procs; for the
# Emby tile (emby.conf): Favourites' tile, icon and text as created, the highlight layer's update by column
FPS="0x0:308:25dfb6e6070502fd48422003cf5ea5f3 0x738230:4:24b4a87b14675a54d0a4aea707bb462c
0x7384cc:4:8f8864c066528789a4678b5e9b1c5cc9 0x7382f0:4:964b9281e740bbf5bb9145d1fc2dd711
0x7383c8:4:9655881e40ea182bd58d3ab3532ed5fb 0x7384d0:4:0c13236aaac518a395f048427147d4cc
0x7384c0:4:a55fc2886b9c1a018806ed1a85ced453 0x62dde8:4:6bd64aeb3183bf90adf086bfea3856d7
0xb636ec:4:73a24fef9931747e365d670be34f72ad 0x66608c:560:48089cdb2866c1a4be94613ba58a9037
0x65fe8c:64:9726520e1c67756783ddaf980c1e5d17 0x6636c8:24:441a274010a8246b0ae82f8e7acfe727
0x664d88:48:37d02557ca8541b981bc0bd12c272479 0x6a6cb4:64:4c79f24004d3e70986926be28eafda18
0x6b3fd0:64:db7243fe1722c0a725f45936098aee66 0x77cc48:64:7969398966727cff4e4c9d3c18f9ef26
0x77cccc:64:29d0646a22eb91850f2fa04793d41f80 0x83701c:64:c2319226e59819c850da6e2e9c95bc89
0x83778c:64:bd277735e06cce49749fd4eb24f6bd8e 0x882dac:108:68300791f60aaa0b5265fe945d8f6c99
0x838580:2064:6e21e89dba9c796289e9293e616352c7 0x81c120:96:d8889b3a0ad1d1d85cbf4dba7797a613
0x81b9a8:128:1dee9ddedb53da40c4b454b357bb1ecf 0x81bdd0:160:3b68bb32181befbc4e7b72dc269742a4
0x37260:144:e8de7c5c7aa5dd85eb8b3450ddf436d8 0x37880:128:1d9e1032ddbb49bdf0edb7b69a85fdcc
0x8384f0:80:62fc6551d85db3ef81dc3db14e99ddb8 0x7df2d8:60:b117130bf2f0bfb06e82b4c5f4f5a34f
0x8224ee:144:048297ca0b73970dd3179af320679945 0x822582:272:c3536f182228d0ed786f51d031df7093
0xadf3b0:56:3fbcac621608012014e9a3adf85e20bf 0x1262ed4:252:c585b258db75a62ed2c9c0e6c9ba344e
0x1262d20:216:68d913dd3f4436d91ec4436a77100b76 0x12612a0:216:ebc91c67f95e7514ff353c2794ea1e06
0x124d2a4:56:394a40d7cceda3a491073e851d28aa8f 0x81bcf8:44:6421b82477de7f3b54866d5d4e32541f
0x81c0bc:52:665244fa514c2ed554cc6281f25777a8 0x29444:12:1b1222ff86af0902958f532c2632f717
0x7772a8:168:00042a44b51406ba34759c0fe404cc78 0x7380d8:4:4e922168e9d81ea7e7a64d6ffa5902ba
0x823aca:202:71fb47fb3c00164091ab5e28e2b78806 0x7b096c:88:c2929b5ed6ae68bfe316831907a54354
0x7c806c:32:6a9da95fbebed6c2b0bd32ba33b87bb1 0x81b1b4:64:a8cf52ba794dbe0118468c53c02bbda9
0x7782f4:60:2f1b7d3e547b258a6190c3c1e27ed778 0x778330:272:7839c4cb4580323ed3953495be6963fe
0x7785c4:64:aec4d61837039e2369cffbf68b616b65 0x778148:60:fc1366b33a61709aa8eb46d4c5d4d379
0x7382e0:4:3598f53eb3d8a561ff29eaa7ebb805de 0x7382ec:4:b11558a15c90bedd35e38c29556cc9c9
0x6b51a0:64:e084c9d08b6561f73431a01f429a5ec6 0x7a1998:72:880172dd45320069dfbb2bb2466d1f50
0x948878:312:9e397205fa3e84cf9a7f86247d7b3b16 0x949580:32:933ad6b1224b5846f7db919d50caa2af
0xa08014:304:959130c0c0a1a853137f6759774c4c65 0xa08144:1820:34b555804c01dde8b1b3fc3cf194ab2d
0x9495f8:192:7db6bdd8ba6d329211e42df0b47a9ad4 0x9faa68:416:16033e2ad7899209cd98a472a0d9daa0
0x961088:1008:25b79cfab75862cf1c5dae5ac42734cf 0x6b7d10:144:ad51a7e4d208da5783b84f5dc7c102bd
0x644ab4:16:41c67e4e875b8b38de1741cddd66789f 0x63c8f4:16:fc288ecb540adc2c15e47541d336c32c
0x6a6864:244:e6a68daf87aed2218b33b34aa47ebe2f 0x9c430c:156:3d8f78ac588db08e4e0ed4789ccdbc50
0x987078:28:3b3cbff3f272e4f87f57ba2c158dc389 0x7a25b0:48:40c4446260f10909e1fc48648503afc4
0x9496e0:216:7c0cddcf09ede6eff4379c840eb6761b 0x95af84:64:49f9ef5f17bf1ac631c38623b73517d5
0x9504cc:176:3a19e213d31690deeab3f53ebf370c33 0x8dd17c:416:289c7de912dd4c3e388c768a4ae499a2
0x8d3c20:48:c1f17cd056c7fd3b8a1d8db792949297 0x81b580:48:524eb42be146173005e2a1e470f2cfa6
0x838044:96:fc366ce341d75d0be48cc0c5a8843f0b 0x838508:92:cb7b0c597db5e21527e933d2c5eb308b
0x663d10:352:815860a6e1660acdb21ad57e694cdc95 0x4f6440:64:eace0980119842cad468b32d4b3d7bd7
0x4f7e58:64:aa6d3c999238a39fc2b84f75ccfaa497 0x4f80b0:64:37842219bc9c381eef6086ae5a3cceee
0x4f6338:64:8d57332a83e9b44c0c2ef21df1bab735 0x6f5568:64:1d26f490a0c60913369f871efec314fd
0x6f6858:64:c72f62cae538123d187abbfd9f2a0e6b 0x6f4b4c:32:cb46349de17c4440b23138f49ece133f
0x6a6e84:64:3ac7632793904c9586b077382f2786cd 0x6a6c74:64:ff40a3b8e2c9c38d9e46d9d753b6d3ff
0x6a705c:64:9dad6d9b06dde3ec3f47ef6c7c1d8943 0x7f29a0:132:8e3db921533d94b2b1b3a44836f070ad
0x9930da:448:99e3bb899f8e65405bab02534012cc12 0x7381dc:4:b01a52837381e9b4417139df26f13618
0x7382d8:4:918b509989b9b89eea374d419e945360 0x7a25e0:48:431c4578aface368400106a38000c57d
0x822b7e:416:cf3834be24b22d83c1013b56d0bf13cf 0x82e1c4:64:22bc0bfa21560ec8175dba416a827c0a
0x883c68:32:630d9c9602b085bc4ddab664f13aeef0 0x646570:148:9538e620832d34ac8bc6ec17d088ad9f
0x63d71c:116:ba871ea3180f97506d21a46fb1c264ea 0x63d8c0:332:38468e856b436ec49834ec157689ee3c
0x63e3fc:168:16f0559cf89bf10df42c6a1811f10aa4 0x81bd40:88:300a175408622cd2f6d477fc2c78f428
0x81c186:112:7a3c4baeb1b2df6886341396ab406f70 0x4e15f0:64:981e9ad0d5b632904133ba1e4a231550
0x4d3944:64:cefdba444c7a0a9a2e4c4cdee0c6b36b 0x4d64d4:64:c8c514de70704f42a4e5b4af5344649a
0x4d66bc:64:9704c3c486bc3623d1b95901160bbc6c 0x4d4dfc:128:ea0f93f8c37c5b4af219be7c5b64490b
0x5047c8:48:cd8b122ef4a20bd39578a4f382a49e17 0x6af9a0:100:6efbfdaa838b78f72b5c53f534c0391f
0x956dfa:26:37039ba2896e80f252c5d47806873884 0xabe370:276:01ff2f6c6aeebfe7609ca05473ec9561
0xabe484:20:2fdc2335ede2f200df66c3e995a3b016 0xa6d57e:204:e272a603938918837841e6578f334add
0xb74984:4:cf69ddbe06ec88758a2e9a5ec21c9d77 0x70c10c:64:a5fdd44eb751f536878d17f25b60a0c7
0xa6b56c:8:d438cdf896ec148df84be84eddcb78e8 0xa6b86c:4:af72c3518e96a83893ea951563bbd310
0x925734:300:e951984782b947f5c2409df4cfaabbf2 0x925a14:16:902f41f52e4e9df80fb05dc88a6dc5c3
0x9261a6:1674:2ba95e9fcdd816e9c1752119a44668dc 0x9233a0:180:037d05b8ea8e30cfd9f57929253e2f32
0x8d86c0:576:d99b0c125aea96e43ec3db725ab757f3 0x8f63c0:222:7152b474d8f50ac32f0c37697e5aad92
0x8ec5ac:276:0675ab51bf4fe1e4d46a6fec031ebc3e 0x8e4b58:1200:13360d460cabc29a9f26ca3a513928aa
0x8e53c0:556:ad0dd3caac4ab84735a75d59b6d17f89 0x8b558e:8:c0a9630327bb2cd56b010ac9db935cd9
0x8d7da8:4:2f4ddaf5208f166ac6cdbca41ebad688 0x8b8494:72:05a862164bda260ad29c83f43fa21fe3
0x7a0cb2:550:5abef3f3c994854eff2447115f1096dd 0x79f500:84:03e1f83418a257a310ec60cf20c7483f
0x6b80b4:64:eebeffaa9b14c1d5db9efe1d9eb95217 0x6aeec4:36:adb40b5456a143df1f56062f73d627b1
0x81c4e2:56:93fbcb9c7e4d0e1f6b0790cb8a8c705d 0x81c6b4:36:3166d27f8d7636fa633b0ee936ee4409
0x7a3e08:136:731882279debd4d7d4aa7c10b1a402b4 0x7a2450:296:0099434e91854c67aa4b9b8494db2546
0x7a21e4:124:89dac7d46fd586a7007b6f157afec489 0x7a2292:54:d86e84ac0e87af8fb15584c0b79c4690
0x7a2640:38:4748e4003d4597f347edfc209efd9240 0x7a21bc:34:3ccdf0f074225eaa0033bcd8e50e75df
0x79f798:426:511214b1fc93a834402b42c158e3d08b 0x7a0b78:128:e7ddff90cc3454d93b31859d480eb6f4
0x7a1ea4:142:93f9a4020b17d4a335d1c83a784604eb 0x79ff50:64:ea9d836ea31df1064c4098157c0556c6
0x6d5960:160:b001ba4dffaf646d53dc039a0e32140c 0x6d5cc8:136:93876e69078aa5596a7cea201c77d8cb
0xb63650:144:bec5fab7228d0b350a9740dea850494a 0xb631cc:96:cc7a5f6848714149dd7f3685b19a407a
0xb62eb0:708:76422ee8af8a73479d9c67b712672138 0x776e9c:256:7edd183763c4cc739b424f4999bce5d9
0x776a80:188:15d32b77036cd3c33ba2f038dfb48d56 0x7382f4:192:377ec1fde4ec65acf6ec5aa2de336cef
0x6b4928:64:14fada268301ed9ddad4cab829dabf31 0x7384bc:4:63181c54556a982fc98a3950c66217cb
0x6b6f9c:64:1c196514f2544a532ed8e32c951814cb 0x738234:4:0ed969432297ed6e68d3344d65f3cda3
0x6b77cc:64:e24cd31b7f7bca4eb028c12c4bfc8dde 0x738240:4:a9559554b9443aa3672ac8edd7b693c1
0x6b29e4:64:3f2cbb7b38d5fc5c12124812a6bef323 0x7384b0:4:11b15ee7a96f5bf84487eca08f1444ce
0x6b6718:64:5933d51e2aa51f383931973518f8a781 0x6f4b68:120:e12d00fccc60ae8d8eb77de2359e1253
0x6f4bf0:112:b2059aaa04fd64361359df46042a908b 0x6f4c64:4:b117d2ffabd58ee600b244e0086ec828
0x4c94e8:8:fc76320dff78a82b845c08bd10ede0bd 0xa85d3c:162:9d77e949ef21ef448a85b3fd4643cab2
0xa852cc:176:0b21eb7370f9480bf9d41d7557908fdf 0xa85888:46:440fbd5172bdeb2a1b6f5d9150f6958b
0xa4d288:256:352436ed6b03fa8ea28c9a22deda3ecd 0x63bce0:64:7897179e741d786df63d7236b9b26f13
0x8b6484:166:d44021c23fddc4ba6c991b7a30e50938 0x8b652c:44:f6fff60e71ed96c9c2b237f232f8e444
0xb6322c:372:415d85500404cccbe56cd88a7b261ae2 0x6d5a00:356:387ae730add8b43ff0f69faa3b80d148
0x6d6498:140:fe1f4e89ff881e99d697910ae09e2355 0x6d5524:152:1fb675f8d2ca3040f63426cca93543da
0x7770a0:80:dc697f6ad7467f4561929ea2c649505f 0x7771e0:20:f631f5e42a02214fe32b5418b26e990f
0x8b5ffc:488:0cc52def029da1cdbb74da21c874d19c 0x8b5714:1808:fcfc33a28ceca251d73936466c41d13b
0x908620:48:302a7e919a9519c6f434543a441329d2 0x9415d4:8:124081aa9dd08de4f536c0c6193ac054
0x941f0c:268:16748eef3095d744bdb96167806725af 0x941874:1440:1e4f3de2688a65745b9e88e160ec5956
0x941e5c:80:98bdcd6369a0183124ab8392c14f6056 0x8ee900:964:5c244fc515ad307a4c8ea4d9cf626b2e
0x8efae8:672:66d6caebd986a2b3d50434dc7fe73120 0x8ee804:10:2b8603559b85683402ffc601c67f1ac0
0x90ad84:190:0534cce0a2a4992a5026dee771167bd9 0x8f2e48:154:d1e516256aee63d62e57b18c4e436f30
0x8e86a8:134:54e6406400209a84dc9ec764e98ab213 0x8ee680:218:2d8ac9a2dee86e88834879899fbdf5b1
0xae8b10:44:f7d65b5e46554fda2fbc1317a7720606 0x778d78:24:1f10b3cb558b8fb5f707eb2a94928695
0x8d4234:92:1216d756647885a1156b4a02710c89cb 0x7d54c4:64:7b89e00703b7851437f69eef45a43cfb
0xb14324:68:8ae4f01492aa2f12623589af8e93221a 0xb39328:332:35aa8b9366b1560877658c4676e52013
0xaec8c6:10:46f7995f129fcf91d346f44af91635b0 0xfafac3:7:c6d9f51e1a20e6fa6c04045518d172a1
0x964b40:92:67154e3249d6a79d06eb1ba23ef782f1 0x964d18:4:c9c8a7baddf90bfe5bd30bd0b6c3919d
0x964f40:36:fc7b99845b85d3c07dfbee0fd3537c62 0x96502c:4:19ac72b0f910b63d47fb8d676884dba5
0x80bcd0:80:6eb332c5acfaee06e6ce85e0919acc6c 0x80bdd0:4:a6aa121f075f6e571d56c86bad099603
0x778af4:116:7f6c098e0a20298b4bcc812f7a13a5b4 0x778b68:16:5a0553b68ca6d909bf3b3482e44e4af8
0x6b77cc:776:a1586de87064068a805bbd90933cc622 0x7a2268:42:6ee7fa918ff377e6be2865b6b0bebaa4
0x7a0fc4:434:2dffddc50e8cc069857774c70817a352 0x79f22c:102:41dc43bd80390b0fc95d8e77dc15a11a
0x8d98c8:96:f4e6e4948fa5fa3179a2a3b056d555c2 0xa4cd90:244:f52449726cbe14ea37d27ba3da78c331
0xa4c12c:56:737cde7d949e2d722a0a96f6a8d78541 0xa4cce8:168:fbdd7c678eac2f5e27ca2a124c580fe0
0xa4caac:204:4c9bab94c5f18d8dabb2fc0fe52ae4a5 0xa4d7ac:108:b0f4ce9b016cbbe05b874bc77790d7d8
0xa4bc94:424:3670b20d5a0ea81185ca42521870a091 0x7a0f00:196:fb09a5c5ad6bad68b65f2a9393faa516
0xb633d0:36:cb4df1c32864e27a37c158efeb23f5e8 0x7d6424:138:5e7f26f32c198a448b133821fc7e3c28
0x8579b6:38:54aff9409e3df7a88a9b65b5d4b8a145 0x857bac:4:54a1102636d181b846b360b34d0dec11
0x9657de:300:57e1d2ddb9c096c4a77a2aa2f9a44641 0x965980:12:a93c5418acd7d26f328854c2492e86f2
0x962474:160:fd5cc30a14bf030acc3eac15b21943c0 0x97ec4:440:d0dbcc8320b19e1250c22c74786ade1b
0xa00aa4:1424:ea85221f7cc5e9093fbee4bc6ffacfa5"
log(){ echo "$*"; }
pid(){ ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}'; }
case "$CMD" in
off) touch $D/menu.off && sync && log "off: no Setup row from the next start (delete $D/menu.off, or sh omenu.sh on, to have it again)"; exit 0;;
tile) case "$2" in
  off) touch $D/tile.off && sync && log "tile off: no Home tile from the next start (sh omenu.sh tile on to have it again)"; exit 0;;
  on) rm -f $D/tile.off && sync && log "tile on: the Home tile from the next start (when OPPO USB Music installed the patch: menu.conf app=music)"; exit 0;;
  *) log "usage: sh omenu.sh tile on | tile off"; exit 2;;
  esac;;
app) case "$2" in
  on) touch $D/omusic-app.on && sync && log "app on: OMUSIC registered from the next start (the Home tile's OK opens it; sh omenu.sh app off to go back)"; exit 0;;
  off) rm -f $D/omusic-app.on && sync && log "app off: no OMUSIC from the next start (the tile opens the page in Setup again)"; exit 0;;
  *) log "usage: sh omenu.sh app on | app off | bootmsg"; exit 2;;
  esac;;
saverhold) case "$2" in
  on) rm -f $D/saver-hold.off && sync && log "saverhold on: no screen saver while a track plays in OMUSIC (from the page's next open)"; exit 0;;
  off) touch $D/saver-hold.off && sync && log "saverhold off: the screen saver also while a track plays (from the page's next open)"; exit 0;;
  *) log "usage: sh omenu.sh saverhold on | saverhold off"; exit 2;;
  esac;;
spectrum) case "$2" in
  on) touch $D/spectrum-test.on && sync && log "spectrum on: fake bars in OMUSIC's page from its next open (a scene with a spectrum line)"; exit 0;;
  off) rm -f $D/spectrum-test.on && sync && log "spectrum off: no bars from the page's next open"; exit 0;;
  fake) touch $D/spectrum-fake.on && sync && log "spectrum fake: the fake pattern instead of the UDP levels from the page's next open"; exit 0;;
  real) rm -f $D/spectrum-fake.on && sync && log "spectrum real: the UDP levels (port 47281) from the page's next open"; exit 0;;
  *) log "usage: sh omenu.sh spectrum on | off | fake | real"; exit 2;;
  esac;;
on|status|check|reopen|bootmsg) ;;
*) log "usage: sh omenu.sh on | off | status | check | reopen [0|1] | tile on | tile off | app on | app off | spectrum on | spectrum off | saverhold on | saverhold off | bootmsg"; exit 2;;
esac
P=${OMENU_PID:-$(pid)}
# at start the patch runs before the player program (the boot chain starts it later): wait for it, within the limit
while [ -z "$P" ] && [ "$CMD" = on ] && [ "$(cut -d. -f1 /proc/uptime)" -lt "$LIMIT" ]; do sleep 1; P=$(pid); done
[ -n "$P" ] || { log "player not running"; exit 1; }
X=$PROC/$P/exe; M=$PROC/$P/mem
fp(){ o=${1%%:*}; r=${1#*:}; [ "$(dd if=$X bs=1 skip=$((o)) count=${r%%:*} 2>/dev/null | md5sum | cut -d' ' -f1)" = ${r#*:} ]; }
[ "$CMD" = reopen ] || [ "$CMD" = bootmsg ] || for f in $FPS; do fp $f || { log "the running player program (md5 $(md5sum < $X | cut -d' ' -f1)) is not supported (${f%:*})"; exit 1; }; done
[ "$CMD" = check ] && { log "supported"; exit 0; }
rdh(){ dd if=$M bs=1 skip=$1 count=$2 2>/dev/null | hexdump -v -e "$2/1 \"%02x\""; }
rd32(){ dd if=$M bs=4 skip=$(($1 / 4)) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
wr32(){ v=$2; printf "\\$(printf %03o $((v & 255)))\\$(printf %03o $((v >> 8 & 255)))\\$(printf %03o $((v >> 16 & 255)))\\$(printf %03o $((v >> 24 & 255)))" \
        | dd of=$M bs=4 seek=$(($1 / 4)) count=1 conv=notrunc 2>/dev/null; }   # one aligned 4-byte write
# reopen [1|0]: the TV page opens when Setup is next resumed (the helper, after a playback the page started
# switched the player to its USB input; with omusic-app.on also after one from the phone while the page was closed:
# dac71.sh's reopen poller, patch 1.5.7; from 1.5.9 the menu's own reopen watch then opens OMUSIC by itself, no key).
# A header word only: no fingerprint check, the menu's own header is checked.
if [ "$CMD" = reopen ]; then
  [ "$(rd32 $XM)" = 1431194959 ] && [ "$(rd32 $((XM + 4)))" -ge 4 ] || { log "reopen: no TV page loaded"; exit 1; }
  wr32 $((XM + 232)) ${2:-1}; exit 0
fi
le32(){ hexdump -v -s $2 -n 4 -e '1/4 "%u"' $1; }      # u32 at an offset of a local file
sgn(){ v=$1; [ $v -ge $((0x80000000)) ] && v=$((v - 0x100000000)); echo $v; }
# bootmsg: the boot message's request word (header version 10); the menu's own timer takes it (state 1 armed -> 2)
if [ "$CMD" = bootmsg ]; then
  [ "$(rd32 $XM)" = 1431194959 ] && [ "$(rd32 $((XM + 4)))" -ge 10 ] || { log "bootmsg: no boot message in the loaded menu"; exit 1; }
  b=$(rd32 $((XM + 312)))
  case $b in
  0) log "bootmsg: off (bootmsg.off, or err $(sgn $(rd32 $((XM + 320)))))"; exit 1;;
  1) wr32 $((XM + 316)) 1; log "bootmsg: asked (shown once the Home menu is up)"; exit 0;;
  *) log "bootmsg: already asked (state $b)"; exit 0;;
  esac
fi
# is anything mapped in [$1, $2)? The maps file is taken in one read (cat); a line that does not parse (the player
# still mapping memory at boot): read again (5 tries), then "in use". (As oppo-dv-mkv's xtmenu.sh.)
mapped1(){ m=$(cat $PROC/$P/maps) || return 2
  while read r x; do
    case $r in *[!0-9a-f-]*|*-*-*|-*|*-) return 2;; *-*) ;; *) return 2;; esac
    s=$((0x${r%-*})); e=$((0x${r#*-})); [ $s -lt $2 ] && [ $e -gt $1 ] && return 0
  done <<EOM
$m
EOM
  return 1; }
mapped(){ n=0; while [ $n -lt 5 ]; do mapped1 $1 $2; r=$?; [ $r -lt 2 ] && return $r; n=$((n + 1)); sleep 1; done; return 0; }
loaded(){ [ "$(rdh $XM 4)" = 4f4d4e55 ]; }
st(){ loaded || { echo "not loaded"; return; }
  echo "status $(rd32 $((XM + 12))) err $(sgn $(rd32 $((XM + 16)))) mode $(rd32 $((XM + 20))) row $(rd32 $((XM + 24))) msgs $(rd32 $((XM + 28)))" \
       "requests $(rd32 $((XM + 32)))/$(sgn $(rd32 $((XM + 36)))) settings $(rd32 $((XM + 40)))/$(sgn $(rd32 $((XM + 44)))) line $(rd32 $((XM + 76)))" \
       "ticks $(rd32 $((XM + 160))) repaints $(rd32 $((XM + 164)))$(tst)"; }
tst(){ [ "$(rd32 $((XM + 4)))" -ge 2 ] || return 0      # the Home tile's fields (header version 2)
  echo " tile $(rd32 $((XM + 172))) err $(sgn $(rd32 $((XM + 176)))) icon $(rd32 $((XM + 200))) opens $(rd32 $((XM + 188)))" \
       "gotos $(rd32 $((XM + 192))) fixes $(rd32 $((XM + 196)))$(tvst)"; }
tvst(){ [ "$(rd32 $((XM + 4)))" -ge 3 ] || return 0      # the TV page (header version 3)
  echo " tv $(rd32 $((XM + 204))) err $(sgn $(rd32 $((XM + 208)))) opens $(rd32 $((XM + 212))) scenes $(rd32 $((XM + 216)))" \
       "images $(rd32 $((XM + 220)))/$(sgn $(rd32 $((XM + 224)))) keys $(rd32 $((XM + 228)))$(inst)"; }
inst(){ [ "$(rd32 $((XM + 4)))" -ge 5 ] || return 0      # the tile and the USB audio input (header version 5)
  echo " input $(sgn $(rd32 $((XM + 236))))$(exst)"; }
exst(){ [ "$(rd32 $((XM + 4)))" -ge 6 ] || return 0      # the server's exit / setup, SETUP over the USB input (version 6)
  echo " exits $(rd32 $((XM + 240))) setups $(rd32 $((XM + 244))) usbsetup $(rd32 $((XM + 248)))$(bnst)"; }
bnst(){ [ "$(rd32 $((XM + 4)))" -ge 7 ] || return 0      # the USB input's banner hidden by the tile (version 7)
  echo " banner $(rd32 $((XM + 252)))/$(rd32 $((XM + 256)))$(bkst)"; }
bkst(){ [ "$(rd32 $((XM + 4)))" -ge 8 ] || return 0      # RETURN at Setup's top level: the page back (version 8)
  echo " backs $(rd32 $((XM + 260)))$(pfst)"; }
bmst(){ [ "$(rd32 $((XM + 4)))" -ge 10 ] || return 0     # the boot message (version 10): state 0 off, 1 armed, 2 asked,
  echo " bootmsg $(rd32 $((XM + 312))) err $(sgn $(rd32 $((XM + 320)))) shows $(rd32 $((XM + 324)))" \
       "end $(rd32 $((XM + 328)))"; }                    # 3 on screen, 4 over, 5 dropped, 6 failed; end 1 its 5 s, 2 Home
                                                        # left, 3 a second tip, 4 no Home menu, 5 no request
# the last new scene (version 9), ms: scene.txt read / put on the widgets / first repaint; its new images decoded, in
# how long (sum), the slowest, in how many batches; taken from the cache; found not downloaded yet; from reading it to
# its last image on screen (0: images still wait); the cache (templates / KiB); the helper's last new scene (its
# fetch, images downloaded, their download time: $RUN/tv/timing)
pfst(){ [ "$(rd32 $((XM + 4)))" -ge 9 ] || return 0
  echo " scene $(rd32 $((XM + 264)))/$(rd32 $((XM + 268)))/$(rd32 $((XM + 272)))" \
       "decoded $(rd32 $((XM + 280))) in $(rd32 $((XM + 276))) max $(rd32 $((XM + 284))) batches $(rd32 $((XM + 308)))" \
       "hits $(rd32 $((XM + 292))) waited $(rd32 $((XM + 296))) done $(rd32 $((XM + 288)))" \
       "cache $(rd32 $((XM + 300)))/$(rd32 $((XM + 304)))K helper $(sed -n 1p ${DAC71_RUN:-/tmp/oppo-dac71}/tv/timing 2>/dev/null | tr -cd ' a-z0-9')$(bmst)$(apst)$(npst)"; }
# OMUSIC (version 12, +332..+400): app 0 off / 1 waiting / 2 registered / 3 refused, its error; app_mngr's handles left /
# their low mark / apps before us, the registration's result; init runs / its error; resumes, pauses, messages, keys,
# RETURN, system keys / HOME, screen saver, tile opens / fallbacks to the page
apst(){ [ "$(rd32 $((XM + 4)))" -ge 12 ] || return 0
  echo " app $(rd32 $((XM + 332))) err $(sgn $(rd32 $((XM + 336)))) handles $(rd32 $((XM + 340)))/$(rd32 $((XM + 344)))" \
       "apps $(rd32 $((XM + 348))) reg $(sgn $(rd32 $((XM + 352)))) init $(rd32 $((XM + 356)))/$(sgn $(rd32 $((XM + 360))))" \
       "resumes $(rd32 $((XM + 364))) pauses $(rd32 $((XM + 368))) msgs $(rd32 $((XM + 372))) keys $(rd32 $((XM + 376)))" \
       "backs $(rd32 $((XM + 380))) syskeys $(rd32 $((XM + 384)))/$(rd32 $((XM + 388))) savers $(rd32 $((XM + 392)))" \
       "opens $(rd32 $((XM + 396))) fallbacks $(rd32 $((XM + 400)))"; }
# stock now-playing (version 12, +404..+452): np 0 not wanted (no flag file at start) / 1 waiting / 2 on / 3 failed,
# its error, shown now, shows / hides / drops to Roon, track texts, covers given / last cover error, the image's last
# result, keys, ticks; the firmware's audio playback state word 0x19afa74 (2: the elapsed time is not updated, 0x949994)
npst(){ [ "$(rd32 $((XM + 4)))" -ge 12 ] || return 0
  echo " np $(rd32 $((XM + 408))) err $(sgn $(rd32 $((XM + 412)))) shown $(rd32 $((XM + 416)))" \
       "shows $(rd32 $((XM + 420)))/$(rd32 $((XM + 424)))/$(rd32 $((XM + 428))) tracks $(rd32 $((XM + 432)))" \
       "covers $(rd32 $((XM + 436)))/$(sgn $(rd32 $((XM + 440)))) img $(sgn $(rd32 $((XM + 452)))) keys $(rd32 $((XM + 444))) ticks $(rd32 $((XM + 448)))" \
       "aud $(rd32 $((0x19afa74)))$(omst)"; }
# the TV page's host and the page in OMUSIC (version 13, +456..+496): host 0 none yet / 1 Setup / 2 OMUSIC (the tv ...
# counters above count the page in either); in OMUSIC: opens, scenes, images, key requests, last error (-1..-6 its
# widgets, -10 the open message, -11 no timer, -20 "setup" refused, -21 "reopen" refused, -22 / -23 below), ticks,
# held keys' repeats dropped, "setup" (Setup over it), RETURN / "exit", "reopen" (back over the USB input's screen)
omst(){ [ "$(rd32 $((XM + 4)))" -ge 13 ] || return 0
  echo " host $(rd32 $((XM + 456))) om opens $(rd32 $((XM + 460))) scenes $(rd32 $((XM + 464))) images $(rd32 $((XM + 468)))" \
       "keys $(rd32 $((XM + 472))) err $(sgn $(rd32 $((XM + 476)))) ticks $(rd32 $((XM + 480))) stale $(rd32 $((XM + 484)))" \
       "setups $(rd32 $((XM + 488))) exits $(rd32 $((XM + 492))) reopens $(rd32 $((XM + 496)))$(swst)"; }
# the switch to the USB audio input under OMUSIC's page (version 14, +500..+508): our pause was the switch's (banner
# hidden, our resume asked), our resume came, the server's SETUP after it consumed (-22 above: our resume refused)
swst(){ [ "$(rd32 $((XM + 4)))" -ge 14 ] || return 0
  echo " switch $(rd32 $((XM + 500))) back $(rd32 $((XM + 504))) eaten $(rd32 $((XM + 508)))$(aust)"; }
# the reopen watch (version 15, +512..+540; patch 1.5.9: the page closed, a playback from the phone, OMUSIC over the USB
# input's screen with no key): 0 off / 1 asked / 2 on / 3 failed, its error (-1 message, -2 / -3 timer), OMUSIC asked,
# refused or expired (-23 above: a_amb_resume_app refused), flags left to the page's own paths, banners hidden before
# the switch, how the last flag ended (1 asked, 2 refused, 3 resume refused, 4 expired, 5 skipped, 6 cleared first) and
# the last one's ms from the flag seen to OMUSIC asked
aust(){ [ "$(rd32 $((XM + 4)))" -ge 15 ] || return 0
  echo " watch $(rd32 $((XM + 512))) err $(sgn $(rd32 $((XM + 516)))) autos $(rd32 $((XM + 520))) fails $(rd32 $((XM + 524)))" \
       "skips $(rd32 $((XM + 528))) hides $(rd32 $((XM + 532))) last $(rd32 $((XM + 536))) ms $(rd32 $((XM + 540)))$(wkst)$(spst)"; }
# the screen saver woken by a playback (version 18, +744..+756; patch 1.5.12): reopen flags that came with the saver
# on top, OMUSIC asked over it, how the last one ended (1 asked, 2 refused, 3 a_amb_resume_app refused: err -24; from
# 1.5.17, 1 s after: 4 OMUSIC on top, 5 the saver still on top, 6 another app on top, 7 OMUSIC after the fallback), its ms
wkst(){ [ "$(rd32 $((XM + 4)))" -ge 18 ] || return 0
  echo " saver flags $(rd32 $((XM + 744))) wakes $(rd32 $((XM + 748))) last $(rd32 $((XM + 752))) ms $(rd32 $((XM + 756)))$(hmst)"; }
# (version 20, +796..+800; patch 1.5.14) OMUSIC asked over the Home menu (the flag, the input already USB), SETUP
# keys eaten within 6 s of a resume of ours (or of a SETUP eaten)
hmst(){ [ "$(rd32 $((XM + 4)))" -ge 20 ] || return 0; echo " homes $(rd32 $((XM + 796))) eaten6s $(rd32 $((XM + 800)))$(shst)"; }
# (version 21, +804..+816; patch 1.5.15) the saver held off while a track plays in OMUSIC: 0 off (saver-hold.off) /
# 1 allowed / 2 held, hold-offs sent (every 5 s), allows sent when the hold ended, seconds held
shst(){ [ "$(rd32 $((XM + 4)))" -ge 21 ] || return 0
  echo " hold $(rd32 $((XM + 804))) holds $(rd32 $((XM + 808))) allows $(rd32 $((XM + 812))) held_s $(rd32 $((XM + 816)))$(wsst)"; }
# (version 23, +836..+1163; patch 1.5.18) the last wake's snapshots (omcore.h struct wsnap, 108 bytes each): wakes
# snapshotted, then [0] before our calls, [1] 1 s after, [2] 2 s after the fallback (3 s): ms, our calls' results
# (timer 3 stop: 0 done / 1 saver not on screen / 2 no timer; the post 0x101c2, the fallback's 0x101c1 or Home's resume:
# 0 / -1; in [2]: timer 3 started again, dmr_active_scrn_svr(1); - none), the app on top, the AM's stack from its top
# (paused apps), depth, stack mode, root id, resumed counts of scrn_svr / OMUSIC (65535: not registered), the saver's
# bytes 0x166a669 on screen, 66a mode, 66b idle timer, 66c timer 2
wsv(){ [ "$1" = 2147483647 ] && echo - || sgn $1; }
wsst(){ [ "$(rd32 $((XM + 4)))" -ge 23 ] || return 0; echo " snaps $(rd32 $((XM + 836)))"; k=0
  while [ $k -lt 3 ]; do o=$((XM + 840 + 108 * k)); k=$((k + 1))
    set -- $(dd if=$M bs=4 skip=$(((o + 12) / 4)) count=4 2>/dev/null | hexdump -v -e '16/1 "%u " "\n"')
    [ $# -eq 16 ] || continue
    n=$(dd if=$M bs=4 skip=$(((o + 28) / 4)) count=20 2>/dev/null | hexdump -v -e '16/1 "%_p" "\n"' | sed 's/\.*$//; s/^$/-/' | tr '\n' ' ')
    t=${n%% *}; st=${n#* }
    echo " [$((k - 1))] ms $(rd32 $o) r $(wsv $(rd32 $((o + 4))))/$(wsv $(rd32 $((o + 8)))) top $t stack ${st% }" \
         "depth $3 mode $4 root $2 res $(($9 + 256 * ${10}))/$((${11} + 256 * ${12})) saver ${13}${14}${15}${16}"
  done; }
# the spectrum test (version 16, +544..+568; patch 1.5.10, flag file spectrum-test.on): 0 off / 1 flag seen / 2
# drawing / 3 failed, its error (-1 widget, -2 template), frames drawn, their average and longest ms (the box's repaint
# included), the longest gap between two frames (ms; 40 wanted) and the frames more than 80 ms after the one before
spst(){ [ "$(rd32 $((XM + 4)))" -ge 16 ] || return 0
  f=$(rd32 $((XM + 552))); echo " spectrum $(rd32 $((XM + 544))) err $(sgn $(rd32 $((XM + 548)))) frames $f" \
       "avg $([ "$f" -gt 0 ] && echo $(( $(rd32 $((XM + 556))) / f )) || echo 0) max $(rd32 $((XM + 560)))" \
       "gap $(rd32 $((XM + 564))) late $(rd32 $((XM + 568)))$(udst)$(slst)"; }
# its real levels (version 19, +760..+792; patch 1.5.13, UDP port 47281): source 1 UDP / 2 fake (spectrum-fake.on),
# socket 1 open / 0 closed / < 0 error (-1098 the port in use), frames taken, lost (seq gaps), old, bad datagrams, ms
# since the last frame taken (none: -1), the last frame's flags (bit 0 audio) and bands, idle ticks not repainted
udst(){ [ "$(rd32 $((XM + 4)))" -ge 19 ] || return 0; f=$(rd32 $((XM + 788)))
  echo " src $(rd32 $((XM + 760))) sock $(sgn $(rd32 $((XM + 764)))) rx $(rd32 $((XM + 768))) lost $(rd32 $((XM + 772)))" \
       "old $(rd32 $((XM + 776))) bad $(rd32 $((XM + 780))) age $(sgn $(rd32 $((XM + 784)))) flags $((f & 255)) bands $((f >> 8))" \
       "still $(rd32 $((XM + 792)))$(stst)"; }
# (version 22, +820..+832; patch 1.5.16) the style drawn (0 thin, 1 segments + tracks, 2 segments, 3 mirrored), the spectrum's
# widgets made (96; 120 once style 1 was drawn; from 1.5.21 192 once style 1 or 3 was drawn), its templates alive (2, 3 in style 1: constant), style changes
stst(){ [ "$(rd32 $((XM + 4)))" -ge 22 ] || return 0
  echo " style $(rd32 $((XM + 820))) widgets $(rd32 $((XM + 824))) tpls $(rd32 $((XM + 828))) rebuilds $(rd32 $((XM + 832)))$(pxst)"; }
# (version 24, +1164; patch 1.5.19) the frames' repaint: Kpx in all and per frame (the moved bars' columns x the
# rows that changed; the whole 1120 x 216 box would be 236)
pxst(){ [ "$(rd32 $((XM + 4)))" -ge 24 ] || return 0; f=$(rd32 $((XM + 552))); k=$(rd32 $((XM + 1164)))
  echo " kpx $k per_frame $([ "$f" -gt 0 ] && echo $((k / f)) || echo 0)$(cbst)"; }
# (version 25, +1168..+1172; patch 1.5.20) the bars drawn, colour changes applied (a new track's colour: new
# templates swapped in, the widgets and template count unchanged)
cbst(){ [ "$(rd32 $((XM + 4)))" -ge 25 ] || return 0; echo " bars $(rd32 $((XM + 1168))) recolours $(rd32 $((XM + 1172)))$(mvst)"; }
# (version 26, +1176; patch 1.5.21: bars 4..48 in styles 1..3) the frames' widget calls per frame (c_wgl_move /
# set_visibility: 2 a moved bar with its peak, x 2 in style 3); with per_frame the frame's cost model
mvst(){ [ "$(rd32 $((XM + 4)))" -ge 26 ] || return 0; f=$(rd32 $((XM + 552)))
  echo " moves_per_frame $([ "$f" -gt 0 ] && echo $(($(rd32 $((XM + 1176))) / f)) || echo 0)$(sgst)"; }
# (version 27, +1180; patch 1.5.22: the scene's optional segment pitch) styles 1..3: the pitch, the slice, the gap
# between slices and the rows (a half's in style 3), all px but rows
sgst(){ [ "$(rd32 $((XM + 4)))" -ge 27 ] || return 0; s=$(rd32 $((XM + 1180))); p=$((s & 255)); g=$((s >> 8 & 255))
  echo " pitch $p slice $((p - g)) gap $g rows $((s >> 16))$(fvst)"; }
# the Emby tile (version 28, +1184..+1200; emby.conf: Favourites replaced): 0 not wanted / 1 waiting / 2 on / 3 failed
# (Favourites left as OPPO made it), its error (-31..-37 a check, -1 / -2 / -3xx the media centre's hook), OKs on it,
# its icon (1 tile-emby.png, 2 OPPO's Network icon), the page's source as last shown (0 OPPO Music, 1 Emby)
fvst(){ [ "$(rd32 $((XM + 4)))" -ge 28 ] || return 0
  echo " emby $(rd32 $((XM + 1184))) err $(sgn $(rd32 $((XM + 1188)))) opens $(rd32 $((XM + 1192))) icon $(rd32 $((XM + 1196)))" \
       "src $(rd32 $((XM + 1200)))$(fwst)"; }
# back to the Emby page after a film (version 29, +1204..+1252; omcore.h fw_step): 0 off / 2 on / 3 failed, the
# watch's state (0 idle, 1 page open, 2 left, 3 a playback, 4 the Home menu back), page opens that armed it,
# playbacks seen after the page, the page asked back, how the last one ended (1 asked, 2 the page left for Home, 3
# another app, 4 (version 29 only) a playback on the USB input, 5 the tile left by the user, 6 Home busy, 7
# power-off, 8 not posted, 9 refused), the input of the last playback, ms from the Home menu to the page asked, then
# the apps on top after each change since the last arm (the first 16, by name from the application manager's table;
# "?" an unknown id). Version 30 (+1256..+1359): the input word at the last tick, then the last 8 transitions, oldest
# first, as <ms since the arm>:<from>><to>[!<end>]:<app on top>:<input>:<the AM's stack from its top, / between>
# (states 0 idle 1 page 2 left 3 playing 4 Home back; "0>0!8" / "0>0!9" the message not posted / refused)
amn(){ [ "$1" -lt 39 ] 2>/dev/null || { echo "?"; return; }
  n=$(dd if=$M bs=1 skip=$((0x013412c4 + 0x128 + 17 * $1)) count=16 2>/dev/null | tr -d '\000' | tr -c 'A-Za-z0-9_\n' .)
  echo "${n:-?}"; }
fwst(){ [ "$(rd32 $((XM + 4)))" -ge 29 ] || return 0; k=$(rd32 $((XM + 1236))); q=""; i=0
  set -- $(dd if=$M bs=1 skip=$((XM + 1240)) count=16 2>/dev/null | hexdump -v -e '16/1 "%u " "\n"')
  while [ $i -lt "$k" ] && [ $i -lt 16 ] && [ $# -gt 0 ]; do q="$q$([ $i -gt 0 ] && echo ">")$(amn $1)"; shift; i=$((i + 1)); done
  echo " film $(rd32 $((XM + 1204))) state $(rd32 $((XM + 1208))) arms $(rd32 $((XM + 1212))) plays $(rd32 $((XM + 1216)))" \
       "asks $(rd32 $((XM + 1220))) last $(rd32 $((XM + 1224))) src $(rd32 $((XM + 1228))) ms $(rd32 $((XM + 1232)))" \
       "tops $k ${q:--}$(ftst)"; }
ftst(){ [ "$(rd32 $((XM + 4)))" -ge 30 ] || return 0; n=$(rd32 $((XM + 1260))); r=""
  k=$((n > 8 ? n - 8 : 0)); while [ $k -lt "$n" ]; do o=$((XM + 1264 + 12 * (k % 8))); k=$((k + 1))
    set -- $(dd if=$M bs=1 skip=$((o + 4)) count=8 2>/dev/null | hexdump -v -e '8/1 "%u " "\n"')
    [ $# -eq 8 ] || continue
    e=""; [ "$2" -gt 0 ] && e="!$2"; st=""
    for x in $5 $6 $7 $8; do [ "$x" = 255 ] || st="$st$([ -n "$st" ] && echo /)$(amn $x)"; done
    r="$r $(rd32 $o):$(($1 >> 4))>$(($1 & 15))$e:$(amn $3):$4:${st:--}"
  done
  echo " input $(rd32 $((XM + 1256))) trans $n${r}"; }
# its slow ticks (version 17, +572..+740; patch 1.5.11): ticks over 60 ms, waits (a tick more than 100 ms after a
# quick one), the longest ms of each phase (spec clock cpaint read apply decode full other), then the last 16 records,
# oldest first, as <ms since the page opened>:<phases, hex: 1 spec 2 clock 4 cpaint 8 read 10 apply 20 decode 40 full
# 80 other 100 wait>:<ms>
slst(){ [ "$(rd32 $((XM + 4)))" -ge 17 ] || return 0
  n=$(rd32 $((XM + 580))); p=""; k=0; while [ $k -lt 8 ]; do p="$p$([ $k -gt 0 ] && echo /)$(rd32 $((XM + 584 + 4 * k)))"; k=$((k + 1)); done
  r=""; k=$((n > 16 ? n - 16 : 0)); while [ $k -lt "$n" ]; do o=$((XM + 616 + 8 * (k % 16))); v=$(rd32 $((o + 4)))
    r="$r $(rd32 $o):$(printf %x $((v >> 16))):$((v & 65535))"; k=$((k + 1)); done
  echo " slow $(rd32 $((XM + 572))) waits $(rd32 $((XM + 576))) phmax $p ring$r"; }
uptime_s(){ cut -d. -f1 /proc/uptime; }
opt(){ [ -f $DV/options.txt ] && tr -d '\r' < $DV/options.txt | grep -v '^[[:space:]]*#' \
  | sed -n "s/^[[:space:]]*$1[[:space:]]*=[[:space:]]*\([A-Za-z0-9_-]*\).*/\1/p" | sed -n '$p' | tr A-Z a-z; }
dvmkv_running(){ grep -l '[o]ppo-dv-mkv/dvmkv[.]sh' /proc/[0-9]*/cmdline 2>/dev/null | grep -q .; }   # (brackets: not grep itself)
# oppo-dv-mkv's Extras page loads only into a Setup nobody changed: wait until it is on (or failed), until this
# boot's dvmkv.log says the step is done (on, off, waiting for Setup, failed), or dvmkv.sh no longer runs. Not its
# "xtmenu: start" (v2.4.3 logs "<part>: start" before each part while its bootdebug file is there)
extras_wait(){
  [ -f $DV/xtmenu.sh ] || { log "Extras: not installed"; return 0; }
  [ "$(opt setup_extras)" = off ] && { log "Extras: off (setup_extras = off)"; return 0; }
  while :; do
    if mapped $XT $((XT + XTLEN)) && [ "$(rdh $XT 4)" = 58544d4e ]; then
      s=$(rd32 $((XT + 12))); case $s in 2|3) log "Extras: status $s"; return 0;; esac
    fi
    l=$(grep "xtmenu:" $DV/dvmkv.log 2>/dev/null | grep -v ': start$' | sed -n '$p'); [ -n "$l" ] && { log "Extras: $l"; return 0; }
    dvmkv_running || { log "Extras: dvmkv.sh does not run (patches skipped this boot?)"; return 0; }
    [ $(uptime_s) -ge $LIMIT ] && { log "Extras: still not there after ${LIMIT} s of uptime, going on"; return 0; }
    sleep 2
  done; }
# the loader stub is shared with dlna.sh (the DLNA disc images hook, patch 1.6.0): one script at a time from stub to its
# last call ($RUN/omload.lock, a directory with the holder's pid; a dead holder's lock is taken over)
LOCK=${DAC71_RUN:-/tmp/oppo-dac71}/omload.lock
lock(){ mkdir -p ${LOCK%/*}; n=0
  until mkdir $LOCK 2>/dev/null; do
    p=; { read p < $LOCK/pid; } 2>/dev/null
    case "$p" in ''|*[!0-9]*) [ $n -ge 10 ] && rm -rf $LOCK;; *) kill -0 $p 2>/dev/null || rm -rf $LOCK;; esac
    n=$((n + 1)); [ $n -gt 600 ] && { log "the loader stub stays locked"; return 1; }; sleep 0.2
  done; echo $$ > $LOCK/pid; }
unlock(){ rm -rf $LOCK; }
# the loader stub in place (ours, or its place still zero) and the real nanosleep known
stub(){ N=$(wc -c < $LBIN); [ $((XL + N)) -le $XLEND ] || { log "omload.bin too big"; exit 1; }
  C=$(hexdump -v -e '/1 "%02x"' $LBIN); c=$(rdh $XL $N)
  if [ -n "$(echo "$c" | tr -d 0)" ] && [ "$(echo $c | cut -c81-)" != "$(echo $C | cut -c81-)" ]; then
    log "place $(printf %x $XL) in use by something else"; exit 1; fi
  ORIG=$(rd32 $GOT); HOOK=$(le32 $LBIN 40); MMAPF=$(le32 $LBIN 44); MUNMAPF=$(le32 $LBIN 48)
  [ $ORIG -ge $((0x40000000)) ] || { log "nanosleep import not resolved or in use ($(printf %x $ORIG))"; exit 1; }
  dd if=$LBIN of=$M bs=1 seek=$XL conv=notrunc 2>/dev/null
  wr32 $((XL + 8)) $ORIG; wr32 $((XL + 4)) 0; }
# loader stub state: 0 idle, 1 requested, 2 running, 3 done. call FN [A0 A1 A2 A3] -> result in $RET
call(){ wr32 $((XL + 12)) $1; wr32 $((XL + 16)) ${2:-0}; wr32 $((XL + 20)) ${3:-0}; wr32 $((XL + 24)) ${4:-0}; wr32 $((XL + 28)) ${5:-0}
  wr32 $((XL + 4)) 1; wr32 $GOT $HOOK; n=0
  while [ "$(rd32 $((XL + 4)))" != 3 ] && [ $n -lt 100 ]; do sleep 0.1; n=$((n + 1)); done
  wr32 $GOT $ORIG; RET=$(rd32 $((XL + 32)))
  [ "$(rd32 $((XL + 4)))" = 3 ] && { wr32 $((XL + 4)) 0; return 0; }
  log "the player did not run the request (state $(rd32 $((XL + 4))))"; return 1; }
case "$CMD" in
status) log "$(st)";;
on)
  rm -f $D/menu.off
  loaded && [ "$(rd32 $((XM + 12)))" = 2 ] && { log "already on ($(st))"; exit 0; }
  loaded && [ "$(rd32 $((XM + 12)))" = 1 ] && { log "waiting for the Setup app ($(st))"; exit 0; }
  loaded && [ "$(rd32 $((XM + 12)))" = 3 ] && { log "failed before: $(st)"; exit 1; }
  # the Setup menu is built by the player some seconds after it starts: category list widget + its descriptor
  n=0; while { [ "$(rd32 $((0x1345158)))" = 0 ] || [ "$(rd32 $((0x126af08)))" = 0 ]; } && [ $n -lt 120 ]; do sleep 1; n=$((n + 1)); done
  [ "$(rd32 $((0x126af08)))" != 0 ] || { log "the player's Setup menu does not exist"; exit 1; }
  extras_wait
  lock || exit 1; trap unlock EXIT
  stub
  if ! loaded; then
    mapped $XM $((XM + XMLEN)) && { log "place $(printf %x $XM) already in use"; exit 1; }
    call $MMAPF $XM $XMLEN 7 $((0x22)) || exit 1               # PROT_RWX, MAP_PRIVATE|ANONYMOUS, no MAP_FIXED
    if [ "$RET" != $XM ]; then
      MR=$RET; [ $MR -lt $((0xfffff000)) ] && call $MUNMAPF $MR $XMLEN
      log "mmap gave $(printf %x $MR), not $(printf %x $XM): nothing loaded"; exit 1
    fi
    dd if=$MBIN of=$M bs=1 seek=$XM conv=notrunc 2>/dev/null
    loaded || { log "writing the code failed"; exit 1; }
  fi
  xm=0; mapped $XT $((XT + XTLEN)) && xm=1
  wr32 $((XM + 72)) $xm
  call $(rd32 $((XM + 8))) 0 || exit 1
  unlock; trap - EXIT
  [ "$RET" = 0 ] || { log "init failed: $(st)"; exit 1; }
  n=0; while [ "$(rd32 $((XM + 12)))" = 1 ] && [ $n -lt 100 ]; do sleep 0.1; n=$((n + 1)); done
  case "$(rd32 $((XM + 12)))" in
  2) log "on ($(st))";;
  1) log "requested: the row appears when Setup is opened next ($(st))";;
  *) log "the Setup thread did not add the row: $(st)"; exit 1;;
  esac;;
esac
