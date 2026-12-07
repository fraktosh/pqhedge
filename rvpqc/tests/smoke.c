/* Runtime smoke test: crt0, link.ld, HTIF print, CSR counters, Zbb/Zbkb/Zbc. */
#include <stdint.h>
#include "hal_perf.h"
#include "hal_io.h"

static volatile uint32_t sink;

int main(void) {
    uint64_t c0 = read_mcycle(), i0 = read_minstret();
    uint32_t acc = 1;
    for (uint32_t i = 0; i < 1000; i++) acc = acc * 3u + i;
    sink = acc;
    uint64_t c1 = read_mcycle(), i1 = read_minstret();

    /* crypto-ext check: clmul(0b1011, 0b1101) = 0b1111111 = 0x7f */
    uint32_t cl;
    __asm__ volatile ("clmul %0, %1, %2" : "=r"(cl) : "r"(0xbu), "r"(0xdu));

    hal_puts("[smoke] hello from RV32\n");
    hal_puts("[smoke] cycles="); hal_put_u64(c1 - c0);
    hal_puts(" instret=");       hal_put_u64(i1 - i0);
    hal_puts("\n[smoke] clmul="); hal_put_hex32(cl); hal_puts("\n");

    if (cl != 0x7fu) { hal_puts("[smoke] FAIL\n"); return 1; }
    hal_puts("[smoke] PASS\n");
    return 0;
}
