OUTPUT_ARCH( "riscv" )
ENTRY( _start )

MEMORY
{
  RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 16M
}

SECTIONS
{
  . = 0x80000000;

  .text : {
    *(.text._start)
    *(.text .text.*)
  } > RAM

  .rodata : {
    . = ALIGN(4);
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
  } > RAM

  .data : {
    . = ALIGN(4);
    *(.data .data.*)
    __global_pointer$ = . + 0x800;
    *(.sdata .sdata.*)
  } > RAM

  .bss : {
    . = ALIGN(4);
    __bss_start = .;
    *(.bss .bss.*)
    *(.sbss .sbss.*)
    *(COMMON)
    . = ALIGN(4);
    __bss_end = .;
  } > RAM

  .tohost : {
    . = ALIGN(64);
    *(.tohost)
  } > RAM

  . = ALIGN(16);
  _stack_bottom = .;
  . = . + 0x40000; /* 256 KB stack */
  _stack_top = .;
  end = .;
  _end = .;
}
