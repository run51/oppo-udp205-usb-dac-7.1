/* OPPO Music menu: a 128 KiB RWX region that omenu.sh has the loader stub map at 0x1b40000 (in the unused gap between
   the player's .bss end 0x1b0f000 and oppo-dv-mkv's regions from 0x1b80000 up); header first. .bss stays inside the
   region (zeroed by mmap, cleared again by om_init). */
SECTIONS {
  . = 0x1b40000;
  .text : { *(.hdr) *(.text*) *(.rodata*) *(.data*) }
  .bss : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; }
  /DISCARD/ : { *(.ARM.*) *(.comment) }
}
ASSERT(__bss_end <= 0x1b60000, "omenu does not fit in its 128 KiB region")
