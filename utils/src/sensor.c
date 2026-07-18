#include "app/terminal.h"
#include "driver/dht.h"
#include "driver/mpu6050.h"
#include "driver/bmp280.h"
#include "lib/string.h"
#include "srv/sensor.h"

#define SENSOR_CMD_SHOW    "show"
#define SENSOR_CMD_PERIOD  "period"
#define SENSOR_CMD_DISABLE "disable"
#define SENSOR_CMD_ENABLE  "enable"
#define SENSOR_CMD_STAT    "stat"
#define SENSOR_CMD_FAILS   "fails"
#define SENSOR_CMD_GROUND  "ground"

#define SENSOR_NAME_DHT "dht"
#define SENSOR_NAME_MPU6050 "mpu6050"
#define SENSOR_NAME_BMP280 "bmp280"

int sensor_cmd_handler(list_ifc *args) {
    if (args->size(args) > 3) {
        return -1;
    }

    const list_node *node = args->get_front(args)->nxt;

    if (strcmp((char*) node->ptr, SENSOR_CMD_SHOW) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        if (strcmp((char*) node->ptr, SENSOR_NAME_DHT) == 0) {
            dht_iface *iface_dht = dht_iface_get();
            if (iface_dht) {
                printf("temperature:   %d C\n"
                    "humidity:      %d %%\n",
                        iface_dht->get_temperature(iface_dht),
                            iface_dht->get_humidity(iface_dht));
            } else {
                printf("DHT driver error\n");
            }
            return 0;
        } else if (strcmp((char*) node->ptr, SENSOR_NAME_MPU6050) == 0) {
            mpu6050_iface *iface_mpu = mpu6050_iface_get();
            if (iface_mpu) {
                printf("accel x, y, z: %d, %d, %d\n"
                       "gyro x, y, z:  %d, %d, %d\n"
                       "temp:          %d C\n",
                       iface_mpu->get_accel_x(iface_mpu),
                       iface_mpu->get_accel_y(iface_mpu),
                       iface_mpu->get_accel_z(iface_mpu),
                       iface_mpu->get_gyro_x(iface_mpu),
                       iface_mpu->get_gyro_y(iface_mpu),
                       iface_mpu->get_gyro_z(iface_mpu),
                       iface_mpu->get_temperature(iface_mpu));
            } else {
                printf("MPU6050 driver error\n");
            }
            return 0;
        } else if (strcmp((char*) node->ptr, SENSOR_NAME_BMP280) == 0) {
            bmp280_iface *iface_bmp = bmp280_iface_get();
            if (iface_bmp) {
                int32_t temp = iface_bmp->get_temperature(iface_bmp);
                int32_t temp_whole = temp / 100;
                int32_t temp_frac = temp % 100;
                if (temp_frac < 0) temp_frac = -temp_frac;

                int32_t alt = iface_bmp->get_altitude(iface_bmp);
                int32_t alt_whole = alt / 100;
                int32_t alt_frac = alt % 100;
                if (alt_frac < 0) alt_frac = -alt_frac;

                printf("temperature:   %d.%02d C\n"
                       "pressure:      %d Pa\n"
                       "altitude:      %d.%02d m\n",
                       temp_whole, temp_frac,
                       iface_bmp->get_pressure(iface_bmp),
                       alt_whole, alt_frac);
            } else {
                printf("BMP280 driver error\n");
            }
            return 0;
        }
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_PERIOD) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }
        char *sensor_name = (char*) node->ptr;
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

        sensors_set_enabled((char*) node->ptr, 0);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_ENABLE) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        sensors_set_enabled((char*) node->ptr, 1);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_FAILS) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        char *sensor_name = (char*) node->ptr;
        printf("%s fail count: %d\n", sensor_name, sensors_get_fails(sensor_name));
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_STAT) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        sensors_print_stat((char*) node->ptr);
        return 0;
    } else if (strcmp((char*) node->ptr, SENSOR_CMD_GROUND) == 0) {
        node = node->nxt;
        if (!node) {
            return -1;
        }

        sensors_reset_ground((char*) node->ptr);
        return 0;
    }

    return -1;
}

#if KERNEL
TERMINAL_CMD(sensor, sensor_cmd_handler, "Read onboard sensor data");
#endif
