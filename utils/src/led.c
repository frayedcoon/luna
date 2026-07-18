#include "app/terminal.h"
#include "lib/string.h"
#include "lib/syscall.h"
#include "common/sys.h"
#include "common/log.h"
#include "srv/led.h"

#if KERNEL
#include "srv/kernel_api.h"
int led_set_enabled(int enabled) {
    const void *conn = kconnect(LED_PORT, 0);
    if (!conn) {
        return -1;
    }

    char *str = enabled ? "1" : "0";
    int ret = kwrite(conn, str, strsize(str));
    if (ret != strsize(str)) {
        kclose(conn);
        return -2;
    }

    int32_t reply = 0;
    ret = ktimed_read(conn, &reply, sizeof(int32_t), 500);
    kclose(conn);

    if (ret != sizeof(int32_t)) {
        return -3;
    }

    return reply;
}
#endif

#define LED_CMD_ENABLE  "enable"
#define LED_CMD_DISABLE "disable"

int led_cmd_handler(list_ifc *args) {
    if (args->size(args) != 2) {
        return -1;
    }

    const list_node *node = args->get_front(args)->nxt;

    int enabled = -1;
    if (strcmp((char*) node->ptr, LED_CMD_ENABLE) == 0) {
        enabled = 1;
    } else if (strcmp((char*) node->ptr, LED_CMD_DISABLE) == 0) {
        enabled = 0;
    }

    if (enabled != -1) {
        int ret = led_set_enabled(enabled);
        if (ret < 0) {
            LOG_ERR("Failed to set led enabled: %d", ret);
            return -2;
        }
    }

    return 0;
}

#if KERNEL
TERMINAL_CMD(led, led_cmd_handler, "Control system LEDs");
#endif
