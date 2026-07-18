#ifndef FS_ELF_H
#define FS_ELF_H

#include "common/common.h"
#include "lib/list.h"

typedef int (*elf_entry)(list_ifc *args);

typedef enum elf_check_err_t {
    ELF_CHECK_OK = 0,
    ELF_CHECK_ERR_MAGIC = -1,
    ELF_CHECK_ERR_WORD_SIZE = -2,
    ELF_CHECK_ERR_ENDIANNESS = -3,
    ELF_CHECK_ERR_HEADER_SIZE = -4,
    ELF_CHECK_ERR_INSTRUCTION_SET = -5,
} elf_check_err;

const void *elf_load_lib(const char *libname);

const void *elf_load_exe(const char *exename);

int elf_unload_lib(const void *elf);

int elf_unload_exe(const void *elf);

elf_entry elf_get_entry(const void *elf);

const void *elf_get_got(const void *elf);

#endif