#include "srv/sensor.h"
#include "driver/dht.h"
#include "driver/mpu6050.h"
#include "driver/bmp280.h"
#include "platform/i2c.h"
#include "platform/spi.h"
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
#define SENSOR_NAME_MPU6050 "mpu6050"
#define SENSOR_NAME_BMP280 "bmp280"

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
 * MPU6050 configuration
 */
#ifndef MPU6050_ADDRESS
#define MPU6050_ADDRESS 0x68
#endif

static const
mpu6050_config mpu_sensor_config = {
    .i2c_base = MPU6050_I2C,
    .address  = MPU6050_ADDRESS
};

static const
i2c_config mpu_i2c_config = {
    .speed   = I2C_SPEED_STANDARD,
    .port    = MPU6050_I2C_PORT,
    .scl_pin = MPU6050_SCL_PIN,
    .sda_pin = MPU6050_SDA_PIN
};

static int mpu6050_enabled = 1;

static const
bmp280_config bmp_sensor_config = {
    .spi_base = BMP280_SPI,
    .port     = BMP280_PORT,
    .cs_pin   = BMP280_CS_PIN,
    .sck_pin  = BMP280_SCK_PIN,
    .miso_pin = BMP280_MISO_PIN,
    .mosi_pin = BMP280_MOSI_PIN
};

static int bmp280_enabled = 1;

/**
 * timer TIM3 configuration (used by DHT sensor)
 */
static const
timer_config tim3_config = {
    .counter_mode = TIMER_COUNTER_MODE_UP,
    .prescaler    = 0x3f,
    .period       = 0xff
};

static uint32_t dht_period = 1000;
static uint32_t mpu6050_period = 1;
static uint32_t bmp280_period = 20;

static int dht_enabled = 1;

static uint32_t dht_failure_counter = 0;
static uint32_t mpu_failure_counter = 0;
static uint32_t bmp_failure_counter = 0;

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
    if (strcmp(sensor_name, SENSOR_NAME_DHT) == 0) {
        dht_period = msec;
    } else if (strcmp(sensor_name, SENSOR_NAME_MPU6050) == 0) {
        mpu6050_period = msec;
    } else if (strcmp(sensor_name, SENSOR_NAME_BMP280) == 0) {
        bmp280_period = msec;
    }
}

void sensors_set_enabled(char *sensor_name, int enabled) {
    if (strcmp(sensor_name, SENSOR_NAME_DHT) == 0) {
        dht_enabled = enabled;
    } else if (strcmp(sensor_name, SENSOR_NAME_MPU6050) == 0) {
        mpu6050_enabled = enabled;
    } else if (strcmp(sensor_name, SENSOR_NAME_BMP280) == 0) {
        bmp280_enabled = enabled;
    }
}

uint32_t sensors_get_period(const char *sensor_name) {
    if (strcmp(sensor_name, SENSOR_NAME_DHT) == 0) {
        return dht_period;
    } else if (strcmp(sensor_name, SENSOR_NAME_MPU6050) == 0) {
        return mpu6050_period;
    } else if (strcmp(sensor_name, SENSOR_NAME_BMP280) == 0) {
        return bmp280_period;
    }
    return 0;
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
    } else if (strcmp(sensor_name, SENSOR_NAME_MPU6050) == 0) {
        printf("[MPU6050]\n");
        printf("Enabled: ");
        if (mpu6050_enabled) {
            printf("yes\n");
        } else {
            printf("no\n");
        }
    } else if (strcmp(sensor_name, SENSOR_NAME_BMP280) == 0) {
        printf("[BMP280]\n");
        printf("Enabled: ");
        if (bmp280_enabled) {
            printf("yes\n");
        } else {
            printf("no\n");
        }
    } else {
        LOG_ERR("Unknown sensor");
    }
}

uint32_t sensors_get_fails(const char *sensor_name) {
    if (strcmp(sensor_name, SENSOR_NAME_DHT) == 0) {
        return dht_failure_counter;
    } else if (strcmp(sensor_name, SENSOR_NAME_MPU6050) == 0) {
        return mpu_failure_counter;
    } else if (strcmp(sensor_name, SENSOR_NAME_BMP280) == 0) {
        return bmp_failure_counter;
    }
    return 0;
}

void sensors_reset_ground(const char *sensor_name) {
    if (strcmp(sensor_name, SENSOR_NAME_BMP280) == 0) {
        bmp280_iface *iface_bmp = bmp280_iface_get();
        if (iface_bmp) {
            iface_bmp->reset_ground_point(iface_bmp);
        }
    }
}

static void sensor_loop(void) {
    timer_init(TIM3, &tim3_config);

    dht_init(&dht_sensor_config);
    dht_iface *iface_dht = dht_iface_get();

    i2c_init(MPU6050_I2C, &mpu_i2c_config);
    mpu6050_init(&mpu_sensor_config);
    mpu6050_iface *iface_mpu = mpu6050_iface_get();

    bmp280_init(&bmp_sensor_config);
    bmp280_iface *iface_bmp = bmp280_iface_get();

    int ret = ksocket(SENSOR_PORT);
    ASSERT(!ret);

    int dht_last_read_time = clock_get();
    int mpu_last_read_time = clock_get();
    int bmp_last_read_time = clock_get();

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
                        sensors_set_period(cmd.name, cmd.arg1);
                        break;
                    case SENSOR_SET_ENABLED:
                        sensors_set_enabled(cmd.name, cmd.arg1);
                        break;
                    case SENSOR_GET_PERIOD:
                        reply = sensors_get_period(cmd.name);
                        break;
                    case SENSOR_PRINT_STAT:
                        sensors_print_stat(cmd.name);
                        break;
                    case SENSOR_GET_FAILS:
                        if (strcmp(cmd.name, SENSOR_NAME_DHT) == 0) {
                            reply = dht_failure_counter;
                        } else if (strcmp(cmd.name, SENSOR_NAME_MPU6050) == 0) {
                            reply = mpu_failure_counter;
                        } else if (strcmp(cmd.name, SENSOR_NAME_BMP280) == 0) {
                            reply = bmp_failure_counter;
                        } else {
                            reply = -1;
                        }
                        break;
                    case SENSOR_RESET_GROUND:
                        sensors_reset_ground(cmd.name);
                        break;
                    default:
                        reply = -2;
                        break;
                }
                kwrite(conn, &reply, sizeof(int32_t));
            }
        }

        int current_time = clock_get();

        if (iface_dht && dht_enabled && (current_time - dht_last_read_time >= (int)dht_period)) {
            if (!iface_dht->read(iface_dht)) {
                dht_failure_counter++;
            } else {
                dht_failure_counter = 0;
            }

            if (dht_failure_counter > SENSOR_MAX_FAILURES) {
                dht_init(&dht_sensor_config);
                dht_failure_counter = 0;
            }
            dht_last_read_time = current_time;
        }

        if (iface_mpu && mpu6050_enabled && (current_time - mpu_last_read_time >= (int)mpu6050_period)) {
            if (!iface_mpu->read(iface_mpu)) {
                mpu_failure_counter++;
            } else {
                mpu_failure_counter = 0;
            }

            if (mpu_failure_counter > SENSOR_MAX_FAILURES) {
                i2c_init(MPU6050_I2C, &mpu_i2c_config);
                mpu6050_init(&mpu_sensor_config);
                mpu_failure_counter = 0;
            }
            mpu_last_read_time = current_time;
        }

        if (iface_bmp && bmp280_enabled && (current_time - bmp_last_read_time >= (int)bmp280_period)) {
            if (!iface_bmp->read(iface_bmp)) {
                bmp_failure_counter++;
            } else {
                bmp_failure_counter = 0;
            }

            if (bmp_failure_counter > SENSOR_MAX_FAILURES) {
                bmp280_init(&bmp_sensor_config);
                bmp_failure_counter = 0;
            }
            bmp_last_read_time = current_time;
        }

        ksleep(1);
    }
}

KERNEL_SRV(sensor, sensor_loop, 1024, 2);
