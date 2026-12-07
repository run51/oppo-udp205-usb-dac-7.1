/* OPPO Music menu: a 192 KiB RWX region that omenu.sh has the loader stub map at 0x1b40000 (in the unused gap between
   the player's .bss end 0x1b0f000 and oppo-dv-mkv's regions from 0x1b80000 up: 0x1b40000..0x1b70000, 64 KiB left free
   before them; 128 KiB until patch 1.5.4); header first. The DLNA disc images hook takes the top 16 KiB of that gap
   (0x1b7c000, player/dlna/omdlna.ld): the menu may grow to 0x1b7c000 at most (omenu.sh's XMLEN with this ASSERT). .bss stays inside the region (zeroed by mmap, cleared again
   by om_init). */
SECTIONS {
  . = 0x1b40000;
  .text : { *(.hdr) *(.text*) *(.rodata*) *(.data*) }
  .bss : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; }
  /DISCARD/ : { *(.ARM.*) *(.comment) }
}
ASSERT(__bss_end <= 0x1b70000, "omenu does not fit in its 192 KiB region")
ASSERT(0x1b70000 <= 0x1b7c000, "the menu's region must end before the DLNA hook's (0x1b7c000)")
