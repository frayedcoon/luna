#include "app/terminal.h"
#include "lib/string.h"

extern terminal_command_context _terminal_start;
extern terminal_command_context _terminal_end;

int help_cmd_handler(list_ifc *args) {
    (void) args;

    printf("Available commands:\n");
    for (terminal_command_context *cmd = (terminal_command_context *) &_terminal_start;
         cmd < (terminal_command_context *) &_terminal_end;
         cmd++) {
        if (cmd->terminal_command_string) {
            printf("  %-10s - %s\n",
                   cmd->terminal_command_string,
                   cmd->terminal_command_description ? cmd->terminal_command_description : "");
        }
    }

    return 0;
}

#if KERNEL
TERMINAL_CMD(help, help_cmd_handler, "Show available commands and description");
#endif
