/* loader stub: the unused end of the player program's .bss page (0x1b0ebd0..0x1b0f000, RWX), after .bss's last byte */
SECTIONS {
  . = 0x1b0ec00;
  .text : { *(.hdr) *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.*) *(.comment) }
}
ASSERT(. <= 0x1b0f000, "omload does not fit before the end of the page")
