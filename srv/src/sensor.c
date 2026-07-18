#include "srv/sensor.h"
#include "driver/dht.h"
#include "target/cfg.h"
#include "kernel/thread.h"
#include "lib/syscall.h"
#include "platform/clock.h"
#include "platform/timer.h"
#include "common/log.h"
#include "common/sys.h"
#include "srv/kernel_api.h"

#define SENSOR_MAX_FAILURES 10

#define DEFAULT_SENSOR_PERIOD 100

#define SENSOR_NAME_DHT "dht"

/**
 * DHT sensor configuration
 */
static const
dht_config dht_sensor_config = {
    .port  = DHT_GPIO_PORT,
    .pin   = DHT_GPIO_PIN,
    .timer = DHT_TIMER
};

/**
 * timer TIM3 configuration (used by DHT sensor)
 */
static const
timer_config tim3_config = {
    .counter_mode = TIMER_COUNTER_MODE_UP,
    .prescaler    = 0x3f,
    .period       = 0xff
};

static uint32_t sensor_period = DEFAULT_SENSOR_PERIOD;

static int dht_enabled = 1;

typedef enum sensor_control_t {
    SENSOR_SET_PERIOD  = 0x00,
    SENSOR_SET_ENABLED = 0x01,
    SENSOR_GET_PERIOD  = 0x02,
    SENSOR_PRINT_STAT  = 0x03,
} sensor_control;

typedef struct sensor_command_t {
    uint8_t command;
    uint32_t arg1;
    char name[16];
} __attribute__((packed)) sensor_command;

void sensors_set_period(uint32_t msec) {
    sensor_period = msec;
}

void sensors_set_enabled(char *sensor_name, int enabled) {
    if (strcmp(sensor_name, SENSOR_NAME_DHT) == 0) {
        dht_enabled = enabled;
    }
}

uint32_t sensors_get_period(void) {
    return sensor_period;
}

void sensors_print_stat(char *sensor_name) {
    if (strcmp(sensor_name, SENSOR_NAME_DHT) == 0) {
        printf("[DHT]\n");
        printf("Enabled: ");
        if (dht_enabled) {
            printf("yes\n");
        } else {
            printf("no\n");
        }
    } else {
        LOG_ERR("Unknown sensor");
    }
}

static void sensor_loop(void) {
    timer_init(TIM3, &tim3_config);

    dht_init(&dht_sensor_config);

    dht_iface *iface_dht = dht_iface_get();

    uint32_t dht_failure_counter = 0;

    int ret = ksocket(SENSOR_PORT);
    ASSERT(!ret);

    int last_read_time = clock_get();

    while (1) {
        const void *client = klisten(SENSOR_PORT);
        if (client) {
            const void *conn = kaccept(SENSOR_PORT, client, 0);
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
                        sensor_period = cmd.arg1;
                        break;
                    case SENSOR_SET_ENABLED:
                        sensors_set_enabled(cmd.name, cmd.arg1);
                        break;
                    case SENSOR_GET_PERIOD:
                        reply = sensor_period;
                        break;
                    case SENSOR_PRINT_STAT:
                        sensors_print_stat(cmd.name);
                        break;
                    default:
                        reply = -2;
                        break;
                }
                kwrite(conn, &reply, sizeof(int32_t));
            }
        }

        if (clock_get() - last_read_time >= (int)sensor_period) {
            if (iface_dht && dht_enabled) {
                if (!iface_dht->read(iface_dht)) {
                    dht_failure_counter++;
                } else {
                    dht_failure_counter = 0;
                }
            }

            if (dht_failure_counter > SENSOR_MAX_FAILURES) {
                LOG_ERR("[DHT] too many consequent failures, disabling sensor");
                dht_failure_counter = 0;
                dht_enabled = 0;
            }

            last_read_time = clock_get();
        }

        ksleep(1);
    }
}

KERNEL_SRV(sensor, sensor_loop, 1024, 2);
