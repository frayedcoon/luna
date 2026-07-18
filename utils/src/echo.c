#include "app/terminal.h"
#include "lib/string.h"

int echo_cmd_handler(list_ifc *args) {
    int sz = args->size(args);
    if (sz != 2) {
        return -1;
    }

    const list_node *node = args->get_front(args);

    printf("%s\n", node->nxt->ptr);

    return 0;
}

#if KERNEL
TERMINAL_CMD(echo, echo_cmd_handler, "Print arguments to stdout");
#endif
