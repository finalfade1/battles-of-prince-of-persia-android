ENTRY(_start)
SECTIONS {
  . = GUEST_ORIGIN;
  .text : { KEEP(*(.text.entry)) *(.text*) *(.rodata*) *(.data*) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) *(.eh_frame*) }
  .bss : { *(.bss*) *(COMMON) }
}
ASSERT(SIZEOF(.bss) == 0, "fixture must not depend on BSS initialization")
