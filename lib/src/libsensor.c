#include "srv/sensor.h"
#include "lib/syscall.h"
#include "lib/string.h"
#include "common/sys.h"
#include "arch/lib.h"




typedef enum sensor_control_t {
    SENSOR_SET_PERIOD  = 0x00,
    SENSOR_SET_ENABLED = 0x01,
    SENSOR_GET_PERIOD  = 0x02,
    SENSOR_PRINT_STAT  = 0x03,
    SENSOR_GET_FAILS   = 0x04,
    SENSOR_RESET_GROUND = 0x05,
} sensor_control;

typedef struct sensor_command_t {
    uint8_t command;
    uint32_t arg1;
    char name[16];
} __attribute__((packed)) sensor_command;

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

void sensors_reset_ground(const char *sensor_name) {
    ENTRY();
    const void *conn = connect(SENSOR_PORT, 0);
    if (conn) {
        sensor_command cmd = {
            .command = SENSOR_RESET_GROUND,
        };
        strcpy(cmd.name, sensor_name);
        write(conn, &cmd, sizeof(sensor_command));
        int32_t reply = 0;
        timed_read(conn, &reply, sizeof(int32_t), 100);
        close(conn);
    }
    EXIT_VOID();
}
