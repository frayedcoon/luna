#include "fs/lib.h"
#include "common/utils.h"
#include "lib/list.h"
#include "lib/string.h"
#include "fs/elf.h"
#include "kernel/memory.h"

list_ifc      *loaded_lib = NULL;
list_ifc      *loaded_exe = NULL;

int init_dynamic_linker(void) {
    if (!loaded_lib) {
        loaded_lib = list_create(cell_alloc, cell_free);
        if (!loaded_lib) {
            return -1;
        }
    }

    if (!loaded_exe) {
        loaded_exe = list_create(cell_alloc, cell_free);
        if (!loaded_exe) {
            return -1;
        }
    }

    return 0;
}

int lib_register(void *ctx) {
    if (!loaded_lib) {
        return -1;
    }

    if (!loaded_lib->insert_after(loaded_lib, NULL, ctx)) {
        return -2;
    }

    return 0;
}

int exe_register(void *ctx) {
    if (!loaded_exe) {
        return -1;
    }

    if (!loaded_exe->insert_after(loaded_exe, NULL, ctx)) {
        return -2;
    }

    return 0;
}

void *lib_loaded(const char *libname) {
    if (!loaded_lib || !libname) {
        return NULL;
    }

    int i = 0;
    for (list_ifc *program = (void *) loaded_lib->get_idx(loaded_lib, i); program;
        program = (void *) loaded_lib->get_idx(loaded_lib, i)) {

        const lib_header *hdr = program->get_idx(program, 0);
        if (hdr->name && !strcmp(hdr->name, libname)) {
            return (void *) program;
        }

        i++;
    }

    return NULL;
}

void *exe_loaded(const char *exename) {
    if (!loaded_exe || !exename) {
        return NULL;
    }

    int i = 0;
    for (list_ifc *program = (void *) loaded_exe->get_idx(loaded_exe, i); program;
        program = (void *) loaded_exe->get_idx(loaded_exe, i)) {

        const lib_header *hdr = program->get_idx(program, 0);
        if (hdr->name && !strcmp(hdr->name, exename)) {
            return (void *) program;
        }

        i++;
    }

    return NULL;
}
