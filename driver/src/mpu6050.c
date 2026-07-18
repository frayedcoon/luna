#include "driver/mpu6050.h"
#include "kernel/memory.h"
#include "lib/string.h"

typedef struct mpu6050_ctx_t {
    mpu6050_iface  iface;
    i2c_iface     *i2c;
    uint8_t        address;

    int16_t        accel_x;
    int16_t        accel_y;
    int16_t        accel_z;
    int16_t        gyro_x;
    int16_t        gyro_y;
    int16_t        gyro_z;
    int16_t        temp;
} mpu6050_ctx;

static mpu6050_ctx *context = NULL;

static int mpu6050_read(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    if (!ctx || !ctx->i2c) return 0;

    //! ACCEL_XOUT_H
    uint8_t reg = 0x3B;
    uint8_t data[14];

    if (ctx->i2c->write_read(ctx->i2c, ctx->address, &reg, 1, data, 14) < 0) {
        return 0;
    }

    ctx->accel_x = (int16_t)((data[0] << 8) | data[1]);
    ctx->accel_y = (int16_t)((data[2] << 8) | data[3]);
    ctx->accel_z = (int16_t)((data[4] << 8) | data[5]);
    
    // Temp_C = (raw_temp / 340) + 36.53
    int16_t raw_temp = (int16_t)((data[6] << 8) | data[7]);
    ctx->temp = (raw_temp / 340) + 36;

    ctx->gyro_x  = (int16_t)((data[8] << 8) | data[9]);
    ctx->gyro_y  = (int16_t)((data[10] << 8) | data[11]);
    ctx->gyro_z  = (int16_t)((data[12] << 8) | data[13]);

    return 1;
}

static int16_t mpu6050_get_accel_x(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->accel_x : 0;
}

static int16_t mpu6050_get_accel_y(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->accel_y : 0;
}

static int16_t mpu6050_get_accel_z(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->accel_z : 0;
}

static int16_t mpu6050_get_gyro_x(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->gyro_x : 0;
}

static int16_t mpu6050_get_gyro_y(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->gyro_y : 0;
}

static int16_t mpu6050_get_gyro_z(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->gyro_z : 0;
}

static int16_t mpu6050_get_temperature(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    return ctx ? ctx->temp : 0;
}

static void mpu6050_destroy(mpu6050_iface *iface) {
    mpu6050_ctx *ctx = (mpu6050_ctx*) iface;
    if (ctx) {
        cell_free(ctx);
        if (context == ctx) {
            context = NULL;
        }
    }
}

int mpu6050_init(const mpu6050_config *config) {
    if (!config) return 0;

    if (context) {
        cell_free(context);
        context = NULL;
    }

    i2c_iface *i2c = i2c_iface_get(config->i2c_base);
    if (!i2c) return 0;

    context = cell_alloc(sizeof(mpu6050_ctx));
    if (!context) return 0;

    memset(context, 0, sizeof(mpu6050_ctx));
    context->i2c = i2c;
    context->address = config->address;

    mpu6050_iface *iface = &context->iface;
    iface->read            = mpu6050_read;
    iface->get_accel_x     = mpu6050_get_accel_x;
    iface->get_accel_y     = mpu6050_get_accel_y;
    iface->get_accel_z     = mpu6050_get_accel_z;
    iface->get_gyro_x      = mpu6050_get_gyro_x;
    iface->get_gyro_y      = mpu6050_get_gyro_y;
    iface->get_gyro_z      = mpu6050_get_gyro_z;
    iface->get_temperature = mpu6050_get_temperature;
    iface->destroy         = mpu6050_destroy;

    i2c->enable(i2c, 1);

    // Wake up MPU6050 (write 0 to PWR_MGMT_1 register 0x6B)
    uint8_t pwr_data[2] = {0x6B, 0x00};
    i2c->transmit(i2c, context->address, pwr_data, 2);

    // Verify WHO_AM_I register (0x75)
    uint8_t who_am_i_reg = 0x75;
    uint8_t who_am_i_val = 0;
    i2c->write_read(i2c, context->address, &who_am_i_reg, 1, &who_am_i_val, 1);

    return 1;
}

mpu6050_iface *mpu6050_iface_get(void) {
    return context ? &context->iface : NULL;
}
