#include "srv/led.h"
#include "lib/syscall.h"
#include "lib/string.h"
#include "common/sys.h"
#include "arch/lib.h"

int led_set_enabled(int enabled) {
    ENTRY();
    const void *conn = connect(LED_PORT, 0);
    if (!conn) {
        EXIT(-1);
    }

    char *str = enabled ? "1" : "0";
    int ret = write(conn, str, strsize(str));
    if (ret != strsize(str)) {
        close(conn);
        EXIT(-2);
    }

    int32_t reply = 0;
    ret = timed_read(conn, &reply, sizeof(int32_t), 500);
    close(conn);

    if (ret != sizeof(int32_t)) {
        EXIT(-3);
    }

    EXIT(reply);
}
