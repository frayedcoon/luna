#include "arch/lib.h"
#include "common/common.h"
#include "common/def.h"

__attribute__((used, naked, aligned(8), short_call))
static const void *find_base(const void *pid) {
    register const pic_data_ctx *pic_base asm ("r7") = NULL;
    asm volatile (
        ".global _PIC_BASE     \n\t"
        ".local _BASE_CONTINUE \n\t"
        "stmdb sp!, {lr}       \n\t"
        "adr r7, _PIC_BASE     \n\t"
        "ldr r7, [r7]          \n\t"
        "b.w _BASE_CONTINUE    \n\t"
        ".balign 4             \n\t"
        "_PIC_BASE:            \n\t"
        ".word 0               \n\t"
        "_BASE_CONTINUE:       \n\t"
        : "=r" (pic_base)
    );
    while (!pic_base);

    register const void *ret asm ("r4") = NULL;
    for (int i = 0; i < pic_base->size; ++i) {
        if (pic_base->entry[i].pid == pid) {
            ret =  pic_base->entry[i].pic_base;
            break;
        }
    }

    while (!ret);

    asm volatile (
        "ldmia sp!, {lr}       \n\t"
        "mov r0, r4            \n\t"
        "bx lr                 \n\t"
        : "=r" (ret)
    );
}

__attribute__((naked, aligned(8), short_call, visibility("hidden")))
const void *pic_setup(void) {
    asm volatile (
        "push {r0-r3, r4-r7, lr}   \n\t"
        "mov r4, r9                 \n\t"
        "mov r0, r8                 \n\t"
        "bl find_base               \n\t"
        "mov r9, r0                 \n\t"
        "str r4, [sp]               \n\t"
        "pop {r0-r3, r4-r7, pc}    \n\t"
    );
}


__attribute__((naked, aligned(8),visibility("hidden")))
void pic_restore(const void * const prv_pic_base) {
    register const void *pic_base asm ("r9") = prv_pic_base;
    asm volatile ("bx lr" : "=r" (pic_base));
}