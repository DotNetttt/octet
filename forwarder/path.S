#include "nds.h"

    .section .rodata
    .balign 4
    .global nds_path
nds_path:
    .asciz OCTET_PATH_MARKER
    .space OCTET_PATH_BYTES - (. - nds_path)
