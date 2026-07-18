#ifndef DRIVER_MPU6050_H
#define DRIVER_MPU6050_H

#include "common/common.h"
#include "platform/i2c.h"

typedef struct mpu6050_iface_t {
    /**
     * @brief      read data from mpu6050 sensor
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     1 on success, 0 on failure
     */
    int (*read)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid accelerometer X-axis value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     acceleration X-axis value
     */
    int16_t (*get_accel_x)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid accelerometer Y-axis value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     acceleration Y-axis value
     */
    int16_t (*get_accel_y)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid accelerometer Z-axis value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     acceleration Z-axis value
     */
    int16_t (*get_accel_z)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid gyroscope X-axis value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     gyroscope X-axis value
     */
    int16_t (*get_gyro_x)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid gyroscope Y-axis value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     gyroscope Y-axis value
     */
    int16_t (*get_gyro_y)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid gyroscope Z-axis value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     gyroscope Z-axis value
     */
    int16_t (*get_gyro_z)(struct mpu6050_iface_t *iface);
    /**
     * @brief      get last valid temperature value
     *
     * @param      iface  mpu6050 driver interface
     *
     * @return     temperature value in Celsius
     */
    int16_t (*get_temperature)(struct mpu6050_iface_t *iface);
    /**
     * @brief      deallocate mpu6050 driver context
     *
     * @param      iface  mpu6050 driver interface
     */
    void (*destroy)(struct mpu6050_iface_t *iface);
} mpu6050_iface;

/**
 * mpu6050 driver configuration
 */
typedef struct mpu6050_config_t {
    i2c      i2c_base;
    uint8_t  address;
} mpu6050_config;

/**
 * @brief      get mpu6050 driver interface
 *
 * @return     mpu6050 driver interface if initialized, otherwise NULL
 */
mpu6050_iface *mpu6050_iface_get(void);

/**
 * @brief      initialize mpu6050 driver
 *
 * @param[in]  config  mpu6050 driver configuration
 *
 * @return     1 on success, 0 on failure
 */
int mpu6050_init(const mpu6050_config *config);

#endif
