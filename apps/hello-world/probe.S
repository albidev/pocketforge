.set noreorder
.text
.globl _start
.ent _start
_start:
    li $v0, 4004
    li $a0, 1
    la $a1, message
    li $a2, 30
    syscall
    li $v0, 4001
    move $a0, $zero
    syscall
.end _start
.section .rodata
message:
    .ascii "PocketForge: Hello, handheld!\n"
.section .note.GNU-stack,"",@progbits
