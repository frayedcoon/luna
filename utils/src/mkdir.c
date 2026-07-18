#include "app/terminal.h"
#include "kernel/thread.h"
#include "lib/string.h"
#include "common/log.h"
#include "common/sys.h"
#include "lib/syscall.h"
#include "srv/vfs.h"

#define IO_BUF_SIZE 32

int mkdir_cmd_handler(list_ifc *args) {
    if (args->size(args) != 2) {
        return -1;
    }

    return 0;
}

#if KERNEL
TERMINAL_CMD(mkdir, mkdir_cmd_handler, "Create directory");
#endif

