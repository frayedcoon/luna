#include "srv/kernel_api.h"
#include "kernel/socket.h"
#include "kernel/thread.h"
#include "arch/svc.h"
#include "common/log.h"

extern void sv_schedule_routine(void*);

int ksocket(uint8_t port) {
    return socket_create(thread_get(NULL), port);
}

const void *kconnect(uint8_t port, uint32_t buffer_size) {
    void * volatile reply = (void *) kconnect;

    int res = socket_connect(port, thread_get(NULL), (const void **) &reply, buffer_size);
    if (res) {
        return NULL;
    }

    while (reply == (void *) kconnect) {
        ksleep(1);
    }

    return reply;
}

const void *klisten(uint8_t port) {
    return socket_listen(port, thread_get(NULL));
}

const void *kaccept(uint8_t port, const void *client, uint32_t buffer_size) {
    return socket_reply(port, thread_get(NULL), client, buffer_size, 1);
}

const void *kselect(uint8_t port) {
    return socket_select(port, thread_get(NULL));
}

int kread(const void *dest, void *data, uint32_t data_size) {
    return socket_read(dest, thread_get(NULL), data, data_size);
}

int kwrite(const void *dest, const void *data, uint32_t data_size) {
    return socket_write(dest, thread_get(NULL), (void *) data, data_size);
}

int kclose(const void *dest) {
    return socket_close(dest, thread_get(NULL));
}

const void *kpeer(const void *dest) {
    return socket_get_peer(dest, thread_get(NULL));
}

int ktimed_read(const void *dest, void *data, uint32_t data_size, uint32_t ms) {
    uint32_t offset = 0;
    int ret = -1;

    while (offset < data_size) {
        ret = kread(dest, (char *)data + offset, data_size - offset);
        if (ret > 0) {
            offset += ret;
        } else if (ret < 0) {
            return ret;
        } else {
            if (!ms) {
                LOG_ERR("ktimed_read: timeout");
                break;
            }
            ksleep(1);
            ms--;
        }
    }

    return (offset == data_size) ? (int)offset : -1;
}

void ksleep(int msec) {
    thread_sleep_request req = {
        .msec = msec,
    };
    sv_call(SVC_RESCHEDULE, &req);
}
