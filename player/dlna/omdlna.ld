/* Player patch, DLNA disc images (derived from oppo-dv-mkv src/dlnaiso/hook/link.ld, MIT, see LICENSE-oppo-dv-mkv):
   a 16 KiB RWX region that dlna.sh has the loader stub (omload) map at 0x1b7c000, the top of the gap between the
   menu's region (0x1b40000..0x1b70000; 0x1b70000..0x1b7c000 stay free for it to grow) and oppo-dv-mkv's xtmenu region
   (0x1b80000). Header first (dlna.sh reads it), then the browser strings (the patched literals point at them), then
   the code; .bss stays inside the region (zeroed by mmap). */
jb_play_normal = 0x1c004b0;  /* JB play_by_index: stock play_by_index call */
jb_play_iso = 0x1c00500;     /* JB play_by_index: ISO branch */
SECTIONS {
  . = 0x1b7c000;
  .text : { *(.hdr) *(.rodata.ext) *(.text.entry) *(.text.jbfix) *(.text*) *(.rodata*) *(.data*) }
  .bss : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; }
  /DISCARD/ : { *(.ARM.*) *(.comment) }
}
ASSERT(__bss_end <= 0x1b80000, "omdlna does not fit in its 16 KiB region")
