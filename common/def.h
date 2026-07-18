#ifndef COMMON_TYPES_H
#define COMMON_TYPES_H

#include "common/common.h"

#define INT_MAX            __INT_MAX__
#define INT_MIN            ~(__INT_MAX__ - 1)

#define NULL               ((void*) 0)

#define asm __asm__

typedef struct pic_data_entry_t {
    const void      *pid;
    const void      *pic_base;
    const void      *data_base;
} __attribute__((packed)) pic_data_entry;

typedef struct pic_data_ctx_t {
    uint8_t          size;
    pic_data_entry   entry[];
} __attribute__((packed)) pic_data_ctx;

#define ASSERT(expr) \
if (!(expr)) {\
    printf("Assertion at %s:%d",__FILE__, __LINE__); \
    while(1); \
}

#define STATIC_ASSERT(cond) typedef char static_assertion_##cond[(cond)?1:-1]

#endif
