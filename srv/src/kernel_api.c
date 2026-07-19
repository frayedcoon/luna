#include "srv/kernel_api.h"
#include "kernel/socket.h"
#include "kernel/thread.h"
#include "arch/svc.h"
#include "common/log.h"
#include "srv/sensor.h"
#include "lib/syscall.h"
#include "lib/string.h"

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

void sensors_set_period(const char *sensor_name, uint32_t msec) {
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_SET_PERIOD,
            .arg1 = msec,
        };
        strcpy(cmd.name, sensor_name);
        kwrite(conn, &cmd, sizeof(sensor_command));
        int32_t reply;
        ktimed_read(conn, &reply, sizeof(int32_t), 100);
        kclose(conn);
    }
}

void sensors_set_enabled(char *sensor_name, int enabled) {
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_SET_ENABLED,
            .arg1 = enabled,
        };
        strcpy(cmd.name, sensor_name);
        kwrite(conn, &cmd, sizeof(sensor_command));
        int32_t reply;
        ktimed_read(conn, &reply, sizeof(int32_t), 100);
        kclose(conn);
    }
}

uint32_t sensors_get_period(const char *sensor_name) {
    uint32_t period = 0;
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_GET_PERIOD,
        };
        strcpy(cmd.name, sensor_name);
        kwrite(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        if (ktimed_read(conn, &reply, sizeof(int32_t), 100) == sizeof(int32_t)) {
            period = reply;
        }
        kclose(conn);
    }
    return period;
}

void sensors_print_stat(char *sensor_name) {
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_PRINT_STAT,
        };
        strcpy(cmd.name, sensor_name);
        kwrite(conn, &cmd, sizeof(sensor_command));
        int32_t reply;
        ktimed_read(conn, &reply, sizeof(int32_t), 100);
        kclose(conn);
    }
}

uint32_t sensors_get_fails(const char *sensor_name) {
    uint32_t fails = 0;
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_GET_FAILS,
        };
        strcpy(cmd.name, sensor_name);
        kwrite(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        if (ktimed_read(conn, &reply, sizeof(int32_t), 100) == sizeof(int32_t)) {
            fails = reply;
        }
        kclose(conn);
    }
    return fails;
}

int sensors_control(const char *sensor_name, uint32_t cmd_code, uint32_t arg) {
    int result = -1;
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_IOCTL,
            .arg1 = cmd_code,
            .arg2 = arg,
        };
        strcpy(cmd.name, sensor_name);
        kwrite(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        if (ktimed_read(conn, &reply, sizeof(int32_t), 100) == sizeof(int32_t)) {
            result = reply;
        }
        kclose(conn);
    }
    return result;
}

int sensors_get_names(char names[8][16]) {
    int count = 0;
    const void *conn = kconnect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_GET_LIST,
        };
        kwrite(conn, &cmd, sizeof(sensor_command));
        sensor_list_reply reply;
        if (ktimed_read(conn, &reply, sizeof(sensor_list_reply), 100) == sizeof(sensor_list_reply)) {
            for (int i = 0; i < reply.count && i < 8; i++) {
                strcpy(names[i], reply.names[i]);
            }
            count = reply.count;
        }
        kclose(conn);
    }
    return count;
}
