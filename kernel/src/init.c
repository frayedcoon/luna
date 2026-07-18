#include "arch/context.h"
#include "arch/svc.h"
#include "arch/systick.h"
#include "platform/clock.h"
#include "kernel/init.h"
#include "kernel/memory.h"
#include "kernel/thread.h"
#include "app/terminal.h"
#include "common/log.h"
#include "target/cfg.h"

#define DYNSYM_ENTRY_SIZE 4

typedef struct rel_plt_t {
    uint32_t addr;
    uint32_t type : 8;
    uint32_t idx  : 24;
} __attribute__((packed)) rel_plt;

extern uint32_t GOT_PLT_START;
extern uint32_t GOT_PLT_END;

extern uint32_t DYNSYM_START;
extern uint32_t DYNSYM_END;

extern rel_plt REL_PLT_START;
extern rel_plt REL_PLT_END;

extern char    DYNSTR_START;
extern char    DYNSTR_END;

/**
 * @brief      basic threads initialization and user mode switch
 */
static
int init_threading(void) {
    int ret = scheduler_init();
    if (ret) {
        return ret;
    }

    //! enter the user mode
    sv_call(SVC_USER_MODE, NULL);

    //! unreachable
    return 0;
}

void init_subsystems(void) {
    systick_init(CLOCK_FREQ);
    clock_init();
    heap_init();
    gpio_init();
    terminal_init();

    if (init_threading()) {
        LOG_ERR("Failed to init threading");
    }

    while (1);
}
