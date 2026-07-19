#include "srv/sensor.h"
#include "lib/syscall.h"
#include "lib/string.h"
#include "common/sys.h"
#include "arch/lib.h"





void sensors_set_period(const char *sensor_name, uint32_t msec) {
    ENTRY();
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_SET_PERIOD,
            .arg1 = msec,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply;
        timed_read(conn, &reply, sizeof(int32_t), 100);
        close(conn);
    }
    EXIT_VOID();
}

void sensors_set_enabled(char *sensor_name, int enabled) {
    ENTRY();
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_SET_ENABLED,
            .arg1 = enabled,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply;
        timed_read(conn, &reply, sizeof(int32_t), 100);
        close(conn);
    }
    EXIT_VOID();
}

uint32_t sensors_get_period(const char *sensor_name) {
    ENTRY();
    uint32_t period = 0;
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_GET_PERIOD,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        if (timed_read(conn, &reply, sizeof(int32_t), 100) == sizeof(int32_t)) {
            period = reply;
        }
        close(conn);
    }
    EXIT(period);
}

void sensors_print_stat(char *sensor_name) {
    ENTRY();
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_PRINT_STAT,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply;
        timed_read(conn, &reply, sizeof(int32_t), 100);
        close(conn);
    }
    EXIT_VOID();
}

uint32_t sensors_get_fails(const char *sensor_name) {
    ENTRY();
    uint32_t fails = 0;
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_GET_FAILS,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        if (timed_read(conn, &reply, sizeof(int32_t), 100) == sizeof(int32_t)) {
            fails = reply;
        }
        close(conn);
    }
    EXIT(fails);
}

int sensors_control(const char *sensor_name, uint32_t cmd_code, uint32_t arg) {
    ENTRY();
    int result = -1;
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_IOCTL,
            .arg1 = cmd_code,
            .arg2 = arg,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        if (timed_read(conn, &reply, sizeof(int32_t), 100) == sizeof(int32_t)) {
            result = reply;
        }
        close(conn);
    }
    EXIT(result);
}

int sensors_get_names(char names[8][16]) {
    ENTRY();
    int count = 0;
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_GET_LIST,
        };
        write(conn, &cmd, sizeof(sensor_command));
        sensor_list_reply reply;
        if (timed_read(conn, &reply, sizeof(sensor_list_reply), 100) == sizeof(sensor_list_reply)) {
            for (int i = 0; i < reply.count && i < 8; i++) {
                strcpy(names[i], reply.names[i]);
            }
            count = reply.count;
        }
        close(conn);
    }
    EXIT(count);
}
