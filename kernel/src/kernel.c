#include "kernel/kernel.h"
#include "kernel/init.h"

int kernel_log_level = 2;

void kernel(void) {
    init_subsystems();

    while(1);
}
