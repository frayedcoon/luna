#include "arch/handler.h"
#include "arch/core.h"
#include "arch/svc.h"
#include "arch/context.h"

#include "kernel/kprintf.h"
#include "kernel/thread.h"

volatile int32_t     systick_msec = 0;

extern void sv_schedule_routine(void*);

extern core_context  *core_context_cur;
extern core_context  *core_context_new;

extern int context_switch_scheduled;

__attribute__((used))
static void print_fault(uint32_t * stack, uint32_t exc) {
    uint32_t hfsr = HFSR;
    uint32_t cfsr = CFSR;

    kprintf("CPU Hard Fault.\n");
    kprintf("EXC_RETURN     : 0x%08x\n", exc);
    kprintf("SCB->HFSR      : 0x%08x\n", hfsr);
    kprintf("SCB->CFSR      : 0x%08x\n", cfsr);

    if (cfsr & 0xFFFF0000) {
        kprintf("  [Usage Fault]:");
        if (cfsr & (1 << 25)) kprintf(" DIVBYZERO");
        if (cfsr & (1 << 24)) kprintf(" UNALIGNED");
        if (cfsr & (1 << 19)) kprintf(" NOCP");
        if (cfsr & (1 << 18)) kprintf(" INVPC");
        if (cfsr & (1 << 17)) kprintf(" INVSTATE");
        if (cfsr & (1 << 16)) kprintf(" UNDEFINSTR");
        kprintf("\n");
    }
    if (cfsr & 0x0000FF00) {
        kprintf("  [Bus Fault]:");
        if (cfsr & (1 << 15)) {
            kprintf(" BFAR_VALID (Addr: 0x%08x)", BFAR);
        }
        if (cfsr & (1 << 12)) kprintf(" LSPERR");
        if (cfsr & (1 << 11)) kprintf(" STKERR");
        if (cfsr & (1 << 10)) kprintf(" UNSTKERR");
        if (cfsr & (1 << 9))  kprintf(" IMPRECISERR");
        if (cfsr & (1 << 8))  kprintf(" PRECISERR");
        kprintf("\n");
    }
    if (cfsr & 0x000000FF) {
        kprintf("  [MemManage Fault]:");
        if (cfsr & (1 << 7)) {
            kprintf(" MMFAR_VALID (Addr: 0x%08x)", MMFAR);
        }
        if (cfsr & (1 << 4)) kprintf(" MSTKERR");
        if (cfsr & (1 << 3)) kprintf(" MUNSTKERR");
        if (cfsr & (1 << 1)) kprintf(" DACCVIOL");
        if (cfsr & (1 << 0)) kprintf(" IACCVIOL");
        kprintf("\n");
    }

    kprintf("Register Dump  :\n");
    kprintf("r0  = 0x%08x\n", stack[0]);
    kprintf("r1  = 0x%08x\n", stack[1]);
    kprintf("r2  = 0x%08x\n", stack[2]);
    kprintf("r3  = 0x%08x\n", stack[3]);
    kprintf("r12 = 0x%08x\n", stack[4]);
    kprintf("lr  = 0x%08x\n", stack[5]);
    kprintf("pc  = 0x%08x\n", stack[6]);
    kprintf("psr = 0x%08x\n", stack[7]);

    foreach_srv(srv) {
        uint8_t flags = srv->data->state.flags;

        kprintf("%c|%c|%c|%c|0x%04x/0x%04x|%s\n",
            (flags & THREAD_RUNNING) ? 'R' : '.',
            (flags & THREAD_ACTIVE) ? 'A' : '.',
            (flags & THREAD_ALIVE) ? 'L' : '.',
            (flags & THREAD_SERVICE) ? 'S' : '.',
            thread_stack_used(srv),
            thread_stack_size(srv),
            srv->name);
    }

    list_ifc *list = thread_list_get();

    const list_node *node = list->get_front(list);

    while (node) {
        thread_ctx *thread = node->ptr;

        uint8_t flags = thread->data->state.flags;

        kprintf("%c|%c|%c|%c|0x%04x/0x%04x|%s\n",
            (flags & THREAD_RUNNING) ? 'R' : '.',
            (flags & THREAD_ACTIVE) ? 'A' : '.',
            (flags & THREAD_ALIVE) ? 'L' : '.',
            (flags & THREAD_SERVICE) ? 'S' : '.',
            thread_stack_used(thread),
            thread_stack_size(thread),
            thread->name);

        node = node->nxt;
    }

    asm volatile("bkpt #00\n\t");
    while (1);
}

void systick_handler(void) {
    sv_schedule_routine(NULL);

    systick_msec++;
}

void pend_sv_handler(void) {
    register uint32_t *old_context asm ("r0") =
        core_context_cur->sw_frame;
    register void *old_stack asm ("r1") =
        core_context_cur->sp;
    register int *need_switch asm ("r2") = &context_switch_scheduled;

    asm volatile(
        "mov r3, #0                          \n\t"
        "str r3, [r2]                        \n\t"
        //! store current sofware context
        "stm    r0!, {r4 - r11}              \n\t"
        //! store current stack pointer
        "mrs    r1, psp                      \n\t"
    );

    core_context_cur->sp = (void*) old_stack;

    (void) old_context;
    (void) old_stack;
    (void) need_switch;

    register uint32_t *new_context asm ("r0") =
        core_context_new->sw_frame;
    register void *new_stack asm ("r1") =
        core_context_new->sp;

    asm volatile(
        //! restore scheduled sofware context
        "ldm      r0!, {r4 - r11}            \n\t"
        //! restore scheduled stack pointer
        "msr      psp, r1                    \n\t"
    );

    (void) new_context;
    (void) new_stack;
}


void default_handler(void) {
    kprintf("unhandled interrupt!!!");
    while (1);
}

void h_fault_handler(void) {
    asm volatile(
        "tst    lr, #0b0100          \n\t"
        "ite    eq                   \n\t"
        "mrseq  r0, msp              \n\t"
        "mrsne  r0, psp              \n\t"
        "mov    r1, lr               \n\t"
        "b      print_fault          \n\t"
    );
}
