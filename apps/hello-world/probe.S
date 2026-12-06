.file "probe.S"
.set noreorder
.text
.globl _start
.ent _start
_start:
    li $v0, 4004
    li $a0, 1
    la $a1, message
    li $a2, message_end - message
    syscall
    li $v0, 4001
    move $a0, $zero
    syscall
.end _start
.section .rodata
message:
    .ascii "PocketForge: Hello, handheld!\n"
message_end:
.section .note.GNU-stack,"",@progbits
