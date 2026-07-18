#include "app/terminal.h"
#include "common/sys.h"
#include "common/log.h"

static int log_cmd_handler(list_ifc *args) {
    if (args->size(args) != 2) {
        printf("Usage: log <level>\n");
        return -1;
    }

    char *level_str = (char *) args->get_idx(args, 1);
    int level = atoi(level_str);

    extern int kernel_log_level;
    kernel_log_level = level;

    return 0;
}

TERMINAL_CMD(log, log_cmd_handler, "Manage log levels");
