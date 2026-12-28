    .section .rodata
    .balign 4
    .global octet_shortcut
    .global octet_shortcut_size
octet_shortcut:
    .incbin "build/shortcut.cia"
    .balign 4
octet_shortcut_size:
    .word octet_shortcut_size - octet_shortcut
