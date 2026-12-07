/* Console output through HTIF (works on Spike). Syscall 64 = write(fd, buf, len). */
#include "hal_io.h"

extern volatile uint64_t tohost;
extern volatile uint64_t fromhost;

#ifdef HAL_UART
/* CVA6 TestHarness: its tohost watcher only handles exit, not print requests,
   so print through the 16550 UART at 0x10000000 (32-bit spaced registers).
   Build with -DHAL_UART for CVA6; leave it out for Spike. */
#define UART_BASE ((volatile uint32_t *)0x10000000u)
#define UART_THR  0
#define UART_LSR  5
static void htif_write(const char *buf, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        while (!(UART_BASE[UART_LSR] & (1u << 5))) { }   /* wait: transmit holding reg empty */
        UART_BASE[UART_THR] = (uint32_t)(uint8_t)buf[i];
    }
    while (!(UART_BASE[UART_LSR] & (1u << 6))) { }       /* wait: transmitter fully empty */
    __asm__ volatile ("fence iorw, iorw" ::: "memory");
}
#else
static void htif_write(const char *buf, uint32_t len) {
    volatile uint64_t magic[8] __attribute__((aligned(64)));
    magic[0] = 64;              /* SYS_write */
    magic[1] = 1;               /* stdout */
    magic[2] = (uint32_t)buf;
    magic[3] = len;
    __asm__ volatile ("fence" ::: "memory");
    tohost = (uint32_t)magic;
    while (fromhost == 0) { }
    fromhost = 0;
}
#endif

void hal_putc(char c) { htif_write(&c, 1); }

/* newlib hook: lets printf()/puts() from libc (e.g. VLSPQC's static main.c) print via HTIF.
   Without it, --specs=nosys.specs supplies an empty _write and printf output is lost. */
int _write(int fd, const char *buf, int len) {
    (void)fd;
    if (len > 0) htif_write(buf, (uint32_t)len);
    return len;
}

void hal_puts(const char *s) {
    uint32_t n = 0;
    while (s[n]) n++;
    htif_write(s, n);
}

void hal_put_u64(uint64_t v) {
    char b[21]; int i = 20; b[i] = 0;
    if (!v) b[--i] = '0';
    while (v) { b[--i] = '0' + (uint32_t)(v % 10); v /= 10; }
    hal_puts(&b[i]);
}

void hal_put_hex32(uint32_t v) {
    static const char h[] = "0123456789abcdef";
    char b[9];
    for (int i = 0; i < 8; i++) b[i] = h[(v >> (28 - 4 * i)) & 0xf];
    b[8] = 0;
    hal_puts(b);
}
