
#include "app/terminal.h"
#include "common/log.h"
#include "fs/fs.h"

int pwd_cmd_handler(list_ifc *args) {
    if (args->size(args) != 1) {
        return -1;
    }

    printf("%s\n", fs_current_path_get());

    return 0;
}

#if KERNEL
TERMINAL_CMD(pwd, pwd_cmd_handler, "Print current working directory");
#endif
