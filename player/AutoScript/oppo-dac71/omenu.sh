#!/bin/sh
# OPPO UDP-205 player patch: its own category in the player's Setup menu (RAM only), named after menu.conf
# (app=music: "OPPO Music", installed by OPPO USB Music; app=dac or none: "USB DAC 7.1"; label=... overrides).
# With app=music it also puts an 8th tile, "OPPO Music", on the Home menu (after Favourites; OK opens Setup on the
# category), unless tile.off is there.
# With bootmsg.off absent (Setup row "Boot Message"), a short message in the middle of the Home menu at start-up
# ("OPPO Music · patch <version>"), when the helper asks for it (dac71.sh, after oppo-dv-mkv's own boot message).
# usage: sh omenu.sh on | off | status | check | tile on | tile off | bootmsg
#   on      load it now (dac71.sh does at every start, unless menu.off is there); removes menu.off
#   off     from the next start on, no row (creates menu.off; the row in memory stays until then)
#   status  what the loaded menu says (status 2 = on; tile 2 = the Home tile on, 0 = not wanted)
#   check   is the running player program one the menu knows (reads only the program file)
#   tile on | tile off   the Home tile from the next start on, or not (removes / creates tile.off)
#   bootmsg the loaded menu shows its boot message now (once the Home menu is up, for 5 s; only once per start)
# How: a 172-byte loader stub goes to the unused end of the player program's .bss page (0x1b0ec00); while a request is
# pending, the program's nanosleep import (GOT 0x11d8b44, called only by x_thread_delay) points at it, and the first
# thread that comes through maps 128 KiB RWX at 0x1b40000 and runs the menu's init; the slot is put back right after.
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
XL=$((0x1b0ec00)); XLEND=$((0x1b0f000)); XM=$((0x1b40000)); XMLEN=$((0x20000)); GOT=$((0x11d8b44))
XT=$((0x1b80000)); XTLEN=$((0x10000)); DV=$UB/oppo-dv-mkv
# fingerprints (file offset:length:md5 of the running program; player/omenu/fp.py): the ELF and program headers
# (the .bss end), the WGL / app calls used, the menu library, Setup's category list (creation, descriptor, callbacks
# and their table, its lines), its message handler and app record, Oppo's UP/DOWN row handling and the box reset,
# the Playback page and Auto Play list (reused), the bar moves, the nanosleep PLT entry and x_thread_delay,
# c_wgl_create_widget, the XMOS firmware query and its ioctl wrapper, the player's timers (create, start, stop,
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
# created, the misc view's tip popup frame (where oppo-dv-mkv's boot message shows) as created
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
0x7a3e08:136:731882279debd4d7d4aa7c10b1a402b4 0xfafac3:7:c6d9f51e1a20e6fa6c04045518d172a1
0x964b40:92:67154e3249d6a79d06eb1ba23ef782f1 0x964d18:4:c9c8a7baddf90bfe5bd30bd0b6c3919d
0x964f40:36:fc7b99845b85d3c07dfbee0fd3537c62 0x96502c:4:19ac72b0f910b63d47fb8d676884dba5
0x80bcd0:80:6eb332c5acfaee06e6ce85e0919acc6c 0x80bdd0:4:a6aa121f075f6e571d56c86bad099603"
log(){ echo "$*"; }
pid(){ ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}'; }
case "$CMD" in
off) touch $D/menu.off && sync && log "off: no Setup row from the next start (delete $D/menu.off, or sh omenu.sh on, to have it again)"; exit 0;;
tile) case "$2" in
  off) touch $D/tile.off && sync && log "tile off: no Home tile from the next start (sh omenu.sh tile on to have it again)"; exit 0;;
  on) rm -f $D/tile.off && sync && log "tile on: the Home tile from the next start (when OPPO USB Music installed the patch: menu.conf app=music)"; exit 0;;
  *) log "usage: sh omenu.sh tile on | tile off"; exit 2;;
  esac;;
on|status|check|reopen|bootmsg) ;;
*) log "usage: sh omenu.sh on | off | status | check | reopen [0|1] | tile on | tile off | bootmsg"; exit 2;;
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
# switched the player to its USB input). A header word only: no fingerprint check, the menu's own header is checked.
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
       "cache $(rd32 $((XM + 300)))/$(rd32 $((XM + 304)))K helper $(sed -n 1p ${DAC71_RUN:-/tmp/oppo-dac71}/tv/timing 2>/dev/null | tr -cd ' a-z0-9')$(bmst)"; }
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
  [ "$RET" = 0 ] || { log "init failed: $(st)"; exit 1; }
  n=0; while [ "$(rd32 $((XM + 12)))" = 1 ] && [ $n -lt 100 ]; do sleep 0.1; n=$((n + 1)); done
  case "$(rd32 $((XM + 12)))" in
  2) log "on ($(st))";;
  1) log "requested: the row appears when Setup is opened next ($(st))";;
  *) log "the Setup thread did not add the row: $(st)"; exit 1;;
  esac;;
esac
