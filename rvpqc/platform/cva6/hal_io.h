#ifndef HAL_IO_H
#define HAL_IO_H
#include <stdint.h>
void hal_putc(char c);
void hal_puts(const char *s);
void hal_put_u64(uint64_t v);
void hal_put_hex32(uint32_t v);
#endif
