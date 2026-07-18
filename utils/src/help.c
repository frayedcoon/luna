#include "app/terminal.h"

int help_cmd_handler(list_ifc *args) {
    (void) args;

    return 0;
}

#if KERNEL
TERMINAL_CMD(help, help_cmd_handler);
#endif
