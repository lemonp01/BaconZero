/* The Nordic startup uses these explicit copy/zero-region symbols. */
ENTRY(Reset_Handler)
PROVIDE(BZ_FLASH_START = 0x00000000);
PROVIDE(BZ_FLASH_LIMIT = 0x00100000);
MEMORY {
    FLASH (rx)  : ORIGIN = BZ_FLASH_START, LENGTH = BZ_FLASH_LIMIT - BZ_FLASH_START
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 256K
}
PHDRS {
    flash PT_LOAD FLAGS(5);
    ram PT_LOAD FLAGS(6);
}
SECTIONS {
    .vectors : ALIGN(4) { KEEP(*(.isr_vector)) } > FLASH :flash
    .text : ALIGN(4) {
        *(.text*) *(.rodata*)
        KEEP(*(.init)) KEEP(*(.fini))
        . = ALIGN(4);
        __preinit_array_start = .;
        KEEP(*(.preinit_array*))
        __preinit_array_end = .;
        __init_array_start = .;
        KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array))
        __init_array_end = .;
        __fini_array_start = .;
        KEEP(*(SORT(.fini_array.*))) KEEP(*(.fini_array))
        __fini_array_end = .;
        . = ALIGN(4);
    } > FLASH :flash
    .ARM.extab : { *(.ARM.extab*) } > FLASH :flash
    .ARM.exidx : {
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
    } > FLASH :flash
    .data : ALIGN(4) {
        __data_start = .;
        *(.data*) *(.sdata*) *(.tdata*)
        . = ALIGN(8);
        __data_end = .;
    } > RAM AT> FLASH :ram
    __data_load_start = LOADADDR(.data);
    /* Empty auxiliary regions: v1 keeps all initialized RAM in .data. */
    __sdata_start = __data_end; __sdata_end = __data_end; __sdata_load_start = __data_load_start;
    __tdata_start = __data_end; __tdata_end = __data_end; __tdata_load_start = __data_load_start;
    __fast_start = __data_end; __fast_end = __data_end; __fast_load_start = __data_load_start;
    .bss (NOLOAD) : ALIGN(4) {
        __bss_start__ = .;
        *(.bss*) *(.sbss*) *(.tbss*) *(COMMON)
        . = ALIGN(4);
        __bss_end__ = .;
    } > RAM :ram
    __sbss_start__ = __bss_end__; __sbss_end__ = __bss_end__;
    __tbss_start__ = __bss_end__; __tbss_end__ = __bss_end__;
    .noinit (NOLOAD) : ALIGN(4) { *(.noinit*) } > RAM :ram
    .heap (COPY) : ALIGN(8) {
        __HeapBase = .;
        end = .; _end = .;
        KEEP(*(.heap*))
        __HeapLimit = .;
    } > RAM :ram
    .stack_dummy (COPY) : { KEEP(*(.stack*)) } > RAM
    __StackTop = ORIGIN(RAM) + LENGTH(RAM);
    __StackLimit = __StackTop - SIZEOF(.stack_dummy);
    PROVIDE(__stack = __StackTop);
    ASSERT(__HeapLimit <= __StackLimit, "BaconZero RAM overlaps main stack")
}
