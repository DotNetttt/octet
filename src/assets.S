#if defined(__arm__)
    .section .rodata
#elif defined(__APPLE__)
    .section __TEXT,__const
#elif defined(_WIN32) || defined(__CYGWIN__)
    .section .rdata,"dr"
#else
    .section .rodata
#endif
    .balign 4
#if defined(__APPLE__)
    .global _octet_font
_octet_font:
#else
    .global octet_font
octet_font:
#endif
    .incbin "assets/font.bin"
    .incbin "assets/OFL-Rubik.txt"
    .byte 0
#if defined(__ELF__) && !defined(__arm__)
    .section .note.GNU-stack,"",@progbits
#endif
