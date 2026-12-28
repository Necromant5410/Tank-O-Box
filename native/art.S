#ifdef __APPLE__
.section __TEXT,__const
.globl _pixels
.p2align 2
_pixels:
#else
.section .rodata
.globl pixels
.balign 4
pixels:
#endif
// pack version 3.0
.incbin "assets.bin"
#ifndef __APPLE__
.section .note.GNU-stack,"",@progbits
#endif
#ifdef __APPLE__
.section __TEXT,__const
.globl _geometry
.p2align 2
_geometry:
#else
.section .rodata
.globl geometry
.balign 4
geometry:
#endif
.incbin "geometry.bin"
