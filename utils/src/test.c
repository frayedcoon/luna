#include "app/terminal.h"

static int test_cmd_handler(list_ifc *args) {
    (void) args;
    return 0;
}

TERMINAL_CMD(test, test_cmd_handler, "Run kernel diagnostic/unit tests");
