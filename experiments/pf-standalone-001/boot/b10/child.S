/* Linux MIPS O32. No interpreter, libc, device access or file I/O. */
#include <asm/unistd.h>
.set noreorder
.text
.globl _start
.ent _start
_start:
    li $v0, __NR_getpid
    syscall
    andi $a0, $v0, 63
    addiu $a0, $a0, 32
    li $v0, __NR_exit
    syscall
.end _start
.section .note.GNU-stack,"",@progbits
