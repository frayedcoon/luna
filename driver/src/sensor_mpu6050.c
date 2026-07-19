#include "srv/sensor.h"
#include "driver/mpu6050.h"
#include "platform/i2c.h"
#include "target/cfg.h"
#include "lib/string.h"

#ifndef MPU6050_ADDRESS
#define MPU6050_ADDRESS 0x68
#endif

static const mpu6050_config mpu_sensor_config = {
    .i2c_base = MPU6050_I2C,
    .address  = MPU6050_ADDRESS
};

static const i2c_config mpu_i2c_config = {
    .speed   = I2C_SPEED_STANDARD,
    .port    = MPU6050_I2C_PORT,
    .scl_pin = MPU6050_SCL_PIN,
    .sda_pin = MPU6050_SDA_PIN
};

static void mpu6050_sensor_init(sensor_iface *self) {
    (void)self;
    i2c_init(MPU6050_I2C, &mpu_i2c_config);
    mpu6050_init(&mpu_sensor_config);
}

static int mpu6050_sensor_read(sensor_iface *self) {
    (void)self;
    mpu6050_iface *iface_mpu = mpu6050_iface_get();
    if (iface_mpu) {
        return iface_mpu->read(iface_mpu);
    }
    return 0;
}

static int mpu6050_sensor_ioctl(sensor_iface *self, uint32_t cmd, uint32_t arg) {
    (void)self;
    if (cmd == SENSOR_CTRL_GET_DRIVER_IFACE) {
        void **out_ptr = (void **)arg;
        *out_ptr = mpu6050_iface_get();
        return 0;
    } else if (cmd == SENSOR_CTRL_SHOW_DATA) {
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
            return 0;
        } else {
            printf("MPU6050 driver error\n");
            return -1;
        }
    }
    return -2;
}

static const sensor_iface mpu6050_iface_impl = {
    .init = mpu6050_sensor_init,
    .read = mpu6050_sensor_read,
    .ioctl = mpu6050_sensor_ioctl,
};

REGISTER_SENSOR(mpu6050, &mpu6050_iface_impl, 1);
