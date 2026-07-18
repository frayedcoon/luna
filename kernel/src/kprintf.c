#include "kernel/kprintf.h"
#include "lib/string.h"
#include "common/sys.h"

void kprintf(const char *fmt, ...) {
    va_list va;
    va_start(va, fmt);

    vfprintf(STDIO, fmt, va);

    va_end(va);
}