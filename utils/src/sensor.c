#include "app/terminal.h"
#include "lib/string.h"
#include "srv/sensor.h"
#include "lib/syscall.h"

#define SENSOR_CMD_SHOW    "show"
#define SENSOR_CMD_PERIOD  "period"
#define SENSOR_CMD_DISABLE "disable"
#define SENSOR_CMD_ENABLE  "enable"
#define SENSOR_CMD_STAT    "stat"
#define SENSOR_CMD_FAILS   "fails"
#define SENSOR_CMD_GROUND  "ground"

static int sensor_exists(const char *name) {
    char names[8][16];
    int count = sensors_get_names(names);
    for (int i = 0; i < count; i++) {
        if (strcmp(names[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

int sensor_cmd_handler(list_ifc *args) {
    if (args->size(args) > 3) {
        return -1;
    }

    if (args->size(args) == 1) {
        printf("Available sensors:\n");
        char names[8][16];
        int count = sensors_get_names(names);
        for (int i = 0; i < count; i++) {
            printf("  %s\n", names[i]);
        }
        return 0;
    }

    const list_node *node = args->get_front(args)->nxt;

    if (strcmp((char*) node->ptr, SENSOR_CMD_SHOW) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }

        sensors_control(sensor_name, SENSOR_CTRL_SHOW_DATA, 0);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_PERIOD) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }
        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }
        node = node->nxt;

        if (node) {
            sensors_set_period(sensor_name, atoi((char*) node->ptr));
        } else {
            printf("%s read period:   %d\n", sensor_name, sensors_get_period(sensor_name));
        }
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_DISABLE) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }
        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }

        sensors_set_enabled(sensor_name, 0);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_ENABLE) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }
        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }

        sensors_set_enabled(sensor_name, 1);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_FAILS) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }
        printf("%s fail count: %d\n", sensor_name, sensors_get_fails(sensor_name));
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_STAT) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }
        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }

        sensors_print_stat(sensor_name);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_GROUND) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }
        char *sensor_name = (char*) node->ptr;
        if (!sensor_exists(sensor_name)) {
            printf("Sensor %s not found or not compiled in\n", sensor_name);
            return 0;
        }

        int ret = sensors_control(sensor_name, SENSOR_BMP280_CTRL_RESET_GROUND, 0);
        if (ret < 0) {
            if (ret == -2) {
                printf("Sensor %s does not support resetting ground\n", sensor_name);
            } else {
                printf("Failed to reset ground: %d\n", ret);
            }
        }
        return 0;
    }

    return -1;
}

#if KERNEL
TERMINAL_CMD(sensor, sensor_cmd_handler, "Read onboard sensor data");
#endif
