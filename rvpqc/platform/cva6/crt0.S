/* Bare-metal startup for Spike / CVA6 (RV32). */
.section .text._start
.global _start
.type _start, @function

_start:
    csrci mstatus, 0x8              /* disable interrupts */

.option push
.option norelax
    la gp, __global_pointer$
.option pop
    la sp, _stack_top

    la t0, __bss_start
    la t1, __bss_end
clear_bss_loop:
    bgeu t0, t1, clear_bss_done
    sw zero, 0(t0)
    addi t0, t0, 4
    j clear_bss_loop
clear_bss_done:

    call main

    /* HTIF exit: tohost = (code << 1) | 1. Raw a0 would not stop Spike. */
    slli a0, a0, 1
    ori  a0, a0, 1
    la t0, tohost
    sw a0, 0(t0)
    sw zero, 4(t0)

park_cpu:
    wfi
    j park_cpu

.size _start, . - _start

.section .tohost, "aw", @progbits
.align 6
.global tohost
tohost:   .dword 0
.global fromhost
fromhost: .dword 0
