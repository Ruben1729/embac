/* nRF54LM20A application core linker script (Cortex-M33, 2036 KiB RRAM, 512 KiB RAM).
 * Reserves the top 16 KiB of RRAM for embac_kv user storage and keeps .embac_log
 * out of flash (INFO section retained in the ELF for host decoding). */
MEMORY {
  RRAM (rx)  : ORIGIN = 0x00000000, LENGTH = 2016K
  RAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 0x7FD00
}

ENTRY(Reset_Handler)
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS {
  .isr_vector : {
    KEEP(*(.isr_vector))
  } > RRAM

  .text : {
    _stext = .;
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
    _etext = .;
  } > RRAM

  _sidata = LOADADDR(.data);
  .data : {
    . = ALIGN(4);
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > RRAM

  .bss (NOLOAD) : {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  .noinit (NOLOAD) : {
    . = ALIGN(4);
    *(.noinit*)
    . = ALIGN(4);
  } > RAM

  /* Tokenized log format strings: zero bytes in flash, kept in ELF for decoder. */
  .embac_log 0 (INFO) : {
    KEEP(*(.embac_log))
  }
}
