#include "srv/sensor.h"
#include "kernel/thread.h"
#include "lib/syscall.h"
#include "platform/clock.h"
#include "common/log.h"
#include "common/sys.h"
#include "srv/kernel_api.h"
#include "lib/string.h"

#define SENSOR_MAX_FAILURES 10

static int srv_sensors_control(const char *sensor_name, uint32_t cmd, uint32_t arg) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, sensor_name) == 0) {
            if (sensor->iface && sensor->iface->ioctl) {
                return sensor->iface->ioctl((sensor_iface *)sensor->iface, cmd, arg);
            }
            return -1;
        }
    }
    return -2;
}

static void srv_sensors_set_period(const char *sensor_name, uint32_t msec) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, sensor_name) == 0) {
            *(sensor->period_ptr) = msec;
            return;
        }
    }
}

static void srv_sensors_set_enabled(char *sensor_name, int enabled) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, sensor_name) == 0) {
            *(sensor->enabled_ptr) = enabled;
            return;
        }
    }
}

static uint32_t srv_sensors_get_period(const char *sensor_name) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, sensor_name) == 0) {
            return *(sensor->period_ptr);
        }
    }
    return 0;
}

static void srv_sensors_print_stat(char *sensor_name) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, sensor_name) == 0) {
            printf("[%s]\n", sensor->name);
            printf("Enabled: %s\n", *(sensor->enabled_ptr) ? "yes" : "no");
            return;
        }
    }
    LOG_ERR("Unknown sensor");
}

static uint32_t srv_sensors_get_fails(const char *sensor_name) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, sensor_name) == 0) {
            return *(sensor->failures_ptr);
        }
    }
    return 0;
}

int sensors_get_list(const sensor_t ***list) {
    static const sensor_t *sensors_array[8];
    int count = 0;
    foreach_sensor(sensor) {
        if (count < 8) {
            sensors_array[count++] = sensor;
        }
    }
    *list = sensors_array;
    return count;
}

const sensor_t *sensors_get(const char *name) {
    foreach_sensor(sensor) {
        if (strcmp(sensor->name, name) == 0) {
            return sensor;
        }
    }
    return NULL;
}

static int srv_sensors_get_names(char names[8][16]) {
    int count = 0;
    foreach_sensor(sensor) {
        if (count < 8) {
            strcpy(names[count++], sensor->name);
        }
    }
    return count;
}

static void sensor_loop(void) {
    foreach_sensor(sensor) {
        if (sensor->iface && sensor->iface->init) {
            sensor->iface->init((sensor_iface *)sensor->iface);
        }
    }

    int ret = ksocket(SENSOR_PORT);
    ASSERT(!ret);

    foreach_sensor(sensor) {
        *(sensor->last_read_ptr) = clock_get();
    }

    while (1) {
        const void *client = klisten(SENSOR_PORT);
        if (client) {
            const void *conn = kaccept(SENSOR_PORT, client, 256);
            if (!conn) {
                LOG_DBG("Failed to accept sensor connection");
            }
        }

        const void *conn = kselect(SENSOR_PORT);
        if (conn) {
            sensor_command cmd;
            int ret = ktimed_read(conn, &cmd, sizeof(sensor_command), 100);
            if (ret == sizeof(sensor_command)) {
                int32_t reply = 0;
                switch (cmd.command) {
                    case SENSOR_SET_PERIOD:
                        srv_sensors_set_period(cmd.name, cmd.arg1);
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                    case SENSOR_SET_ENABLED:
                        srv_sensors_set_enabled(cmd.name, cmd.arg1);
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                    case SENSOR_GET_PERIOD:
                        reply = srv_sensors_get_period(cmd.name);
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                    case SENSOR_PRINT_STAT:
                        srv_sensors_print_stat(cmd.name);
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                    case SENSOR_GET_FAILS:
                        reply = srv_sensors_get_fails(cmd.name);
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                    case SENSOR_IOCTL:
                        reply = srv_sensors_control(cmd.name, cmd.arg1, cmd.arg2);
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                    case SENSOR_GET_LIST: {
                        sensor_list_reply list_rep;
                        memset(&list_rep, 0, sizeof(sensor_list_reply));
                        list_rep.count = srv_sensors_get_names(list_rep.names);
                        kwrite(conn, &list_rep, sizeof(sensor_list_reply));
                        break;
                    }
                    case SENSOR_GET_IFACE: {
                        sensor_iface_reply iface_rep;
                        memset(&iface_rep, 0, sizeof(sensor_iface_reply));
                        const sensor_t *sensor = sensors_get(cmd.name);
                        if (sensor) {
                            strcpy(iface_rep.name, sensor->name);
                            iface_rep.enabled = *(sensor->enabled_ptr);
                            iface_rep.period = *(sensor->period_ptr);
                            iface_rep.fails = *(sensor->failures_ptr);
                            if (sensor->iface && sensor->iface->ioctl) {
                                void *drv_iface = NULL;
                                sensor->iface->ioctl((sensor_iface *)sensor->iface, SENSOR_CTRL_GET_DRIVER_IFACE, (uint32_t)&drv_iface);
                                iface_rep.driver_iface = drv_iface;
                            }
                        }
                        kwrite(conn, &iface_rep, sizeof(sensor_iface_reply));
                        break;
                    }
                    default:
                        reply = -2;
                        kwrite(conn, &reply, sizeof(int32_t));
                        break;
                }
            }
        }

        int current_time = clock_get();

        foreach_sensor(sensor) {
            if (*(sensor->enabled_ptr) && (current_time - *(sensor->last_read_ptr) >= (int)*(sensor->period_ptr))) {
                if (sensor->iface && sensor->iface->read) {
                    if (!sensor->iface->read((sensor_iface *)sensor->iface)) {
                        (*(sensor->failures_ptr))++;
                    } else {
                        *(sensor->failures_ptr) = 0;
                    }
                }

                if (*(sensor->failures_ptr) > SENSOR_MAX_FAILURES) {
                    if (sensor->iface && sensor->iface->init) {
                        sensor->iface->init((sensor_iface *)sensor->iface);
                    }
                    *(sensor->failures_ptr) = 0;
                }
                *(sensor->last_read_ptr) = current_time;
            }
        }

        ksleep(1);
    }
}

KERNEL_SRV(sensor, sensor_loop, 1024, 2);
