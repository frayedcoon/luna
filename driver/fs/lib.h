#ifndef FS_LIB_H
#define FS_LIB_H

#include "common/common.h"
#include "common/def.h"

typedef struct lib_header_t {
    char             *name;
    uint32_t          entry_offset;
    pic_data_ctx      pic_data;
} __attribute__((packed)) lib_header;

int init_dynamic_linker(void);

int lib_register(void *ctx);

int exe_register(void *ctx);

void *lib_loaded(const char *libname);

void *exe_loaded(const char *exename);

#endif