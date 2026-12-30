    .section .rodata.boot,"a"
    .balign 4
    .global numen_boot
numen_boot:  .incbin "boot.bin"
