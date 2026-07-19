#include "srv/elrs.h"
#include "kernel/thread.h"
#include "lib/syscall.h"
#include "srv/kernel_api.h"
#include "common/log.h"
#include "common/def.h"

void elrs_loop(void) {
    int ret = ksocket(ELRS_PORT);
    ASSERT(!ret);

    while (1) {
        const void *client = klisten(ELRS_PORT);
        if (client) {
            const void *conn = kaccept(ELRS_PORT, client, 0);
            if (!conn) {
                LOG_DBG("Failed to accept ELRS connection");
            }
        }

        const void *conn = kselect(ELRS_PORT);
        if (conn) {
            char io_buffer[32];
            int ret = ktimed_read(conn, io_buffer, sizeof(io_buffer), 100);
            if (ret > 0) {
                int32_t reply = 0;
                kwrite(conn, &reply, sizeof(int32_t));
            }
        }

        ksleep(100);
    }
}

KERNEL_SRV(elrs, elrs_loop, 128, 2);
