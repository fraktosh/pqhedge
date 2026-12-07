#ifndef HAL_PERF_H
#define HAL_PERF_H
#include <stdint.h>

static inline uint64_t read_mcycle(void) {
#if __riscv_xlen == 32
    uint32_t high, low, check;
    do {
        __asm__ volatile ("csrr %0, mcycleh" : "=r"(high));
        __asm__ volatile ("csrr %0, mcycle"  : "=r"(low));
        __asm__ volatile ("csrr %0, mcycleh" : "=r"(check));
    } while (high != check);
    return (((uint64_t)high) << 32) | low;
#else
    uint64_t c;
    __asm__ volatile ("csrr %0, mcycle" : "=r"(c));
    return c;
#endif
}

static inline uint64_t read_minstret(void) {
#if __riscv_xlen == 32
    uint32_t high, low, check;
    do {
        __asm__ volatile ("csrr %0, minstreth" : "=r"(high));
        __asm__ volatile ("csrr %0, minstret"  : "=r"(low));
        __asm__ volatile ("csrr %0, minstreth" : "=r"(check));
    } while (high != check);
    return (((uint64_t)high) << 32) | low;
#else
    uint64_t i;
    __asm__ volatile ("csrr %0, minstret" : "=r"(i));
    return i;
#endif
}
#endif
