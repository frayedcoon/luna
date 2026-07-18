#include "driver/bmp280.h"
#include "kernel/memory.h"
#include "lib/string.h"

typedef struct bmp280_calib_t {
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
} bmp280_calib;

typedef struct bmp280_ctx_t {
    bmp280_iface  iface;
    spi_iface    *spi;
    bmp280_calib  cal;

    int32_t       temp_compensated;
    uint32_t      press_compensated;
    int32_t       altitude_compensated;
    uint32_t      ground_pressure;
    int32_t       t_fine;
} bmp280_ctx;

static bmp280_ctx *context = NULL;

static void bmp280_write_reg(spi_iface *spi, uint8_t reg, uint8_t val) {
    spi->select(spi, 0);
    uint8_t buf[2] = { reg & 0x7F, val };
    spi->transmit(spi, buf, 2);
    spi->select(spi, 1);
}

static void bmp280_read_regs(spi_iface *spi, uint8_t reg, uint8_t *data, uint32_t len) {
    spi->select(spi, 0);
    uint8_t reg_addr = reg | 0x80;
    spi->transmit(spi, &reg_addr, 1);
    spi->receive(spi, data, len);
    spi->select(spi, 1);
}

static uint64_t div64(uint64_t num, uint64_t den) {
    if (den == 0) return 0;
    uint64_t quot = 0;
    uint64_t temp = 1;
    while (den <= num && (den & (1ULL << 63)) == 0) {
        den <<= 1;
        temp <<= 1;
    }
    while (temp > 0) {
        if (num >= den) {
            num -= den;
            quot |= temp;
        }
        den >>= 1;
        temp >>= 1;
    }
    return quot;
}

static int bmp280_read(bmp280_iface *iface) {
    bmp280_ctx *ctx = (bmp280_ctx*) iface;
    if (!ctx || !ctx->spi) return 0;

    uint8_t data[6];
    bmp280_read_regs(ctx->spi, 0xF7, data, 6);

    int32_t adc_P = (int32_t)(((uint32_t)data[0] << 12) | ((uint32_t)data[1] << 4) | ((uint32_t)data[2] >> 4));
    int32_t adc_T = (int32_t)(((uint32_t)data[3] << 12) | ((uint32_t)data[4] << 4) | ((uint32_t)data[5] >> 4));

    // Temperature Compensation
    int32_t var1, var2;
    var1 = ((((adc_T >> 3) - ((int32_t)ctx->cal.dig_T1 << 1))) * ((int32_t)ctx->cal.dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((int32_t)ctx->cal.dig_T1)) * ((adc_T >> 4) - ((int32_t)ctx->cal.dig_T1))) >> 12) * ((int32_t)ctx->cal.dig_T3)) >> 14;
    ctx->t_fine = var1 + var2;
    ctx->temp_compensated = (ctx->t_fine * 5 + 128) >> 8;

    // Pressure Compensation (64-bit math to prevent overflow)
    int64_t p_var1, p_var2, p;
    p_var1 = ((int64_t)ctx->t_fine) - 128000;
    p_var2 = p_var1 * p_var1 * (int64_t)ctx->cal.dig_P6;
    p_var2 = p_var2 + ((p_var1 * (int64_t)ctx->cal.dig_P5) << 17);
    p_var2 = p_var2 + (((int64_t)ctx->cal.dig_P4) << 35);
    p_var1 = ((p_var1 * p_var1 * (int64_t)ctx->cal.dig_P3) >> 8) + ((p_var1 * (int64_t)ctx->cal.dig_P2) << 12);
    p_var1 = (((((int64_t)1) << 47) + p_var1)) * ((int64_t)ctx->cal.dig_P1) >> 33;
    if (p_var1 == 0) {
        ctx->press_compensated = 0;
    } else {
        p = 1048576 - adc_P;
        uint64_t num = (uint64_t)(((p << 31) - p_var2) * 3125);
        uint64_t den = (uint64_t)p_var1;
        p = (int64_t)div64(num, den);
        p_var1 = (((int64_t)ctx->cal.dig_P9) * (p >> 13) * (p >> 13)) >> 25;
        p_var2 = (((int64_t)ctx->cal.dig_P8) * p) >> 19;
        p = ((p + p_var1 + p_var2) >> 8) + (((int64_t)ctx->cal.dig_P7) << 4);
        ctx->press_compensated = (uint32_t)(p >> 12);
    }

    if (ctx->ground_pressure == 0) {
        ctx->ground_pressure = ctx->press_compensated;
    }

    if (ctx->ground_pressure > 0) {
        int32_t diff = (int32_t)ctx->ground_pressure - (int32_t)ctx->press_compensated;
        int32_t D = (diff * 10000) / (int32_t)(ctx->ground_pressure / 100);
        int32_t D2 = (D * D) / 1000000;
        int32_t alt = (8434 * D + 3415 * D2) / 10000;
        ctx->altitude_compensated = alt;
    } else {
        ctx->altitude_compensated = 0;
    }

    return 1;
}

static int32_t bmp280_get_temperature(bmp280_iface *iface) {
    bmp280_ctx *ctx = (bmp280_ctx*) iface;
    return ctx ? ctx->temp_compensated : 0;
}

static uint32_t bmp280_get_pressure(bmp280_iface *iface) {
    bmp280_ctx *ctx = (bmp280_ctx*) iface;
    return ctx ? ctx->press_compensated : 0;
}

static int32_t bmp280_get_altitude(bmp280_iface *iface) {
    bmp280_ctx *ctx = (bmp280_ctx*) iface;
    return ctx ? ctx->altitude_compensated : 0;
}

static void bmp280_reset_ground_point(bmp280_iface *iface) {
    bmp280_ctx *ctx = (bmp280_ctx*) iface;
    if (ctx) {
        ctx->ground_pressure = ctx->press_compensated;
    }
}

static void bmp280_destroy(bmp280_iface *iface) {
    bmp280_ctx *ctx = (bmp280_ctx*) iface;
    if (ctx) {
        cell_free(ctx);
        if (context == ctx) {
            context = NULL;
        }
    }
}

int bmp280_init(const bmp280_config *config) {
    if (!config) return 0;

    if (context) {
        cell_free(context);
        context = NULL;
    }

    // Configure SPI pin structures and initialize SPI peripheral
    spi_config spi_cfg = {
        .prescaler = SPI_PRESCALER_16,
        .mode      = SPI_MODE_MASTER,
        .cpol      = 0,
        .cpha      = 0,
        .port      = config->port,
        .cs_pin    = config->cs_pin,
        .sck_pin   = config->sck_pin,
        .miso_pin  = config->miso_pin,
        .mosi_pin  = config->mosi_pin
    };

    spi_init(config->spi_base, &spi_cfg);
    spi_iface *spi = spi_iface_get(config->spi_base);
    if (!spi) return 0;

    context = cell_alloc(sizeof(bmp280_ctx));
    if (!context) return 0;

    memset(context, 0, sizeof(bmp280_ctx));
    context->spi = spi;

    bmp280_iface *iface = &context->iface;
    iface->read            = bmp280_read;
    iface->get_temperature = bmp280_get_temperature;
    iface->get_pressure    = bmp280_get_pressure;
    iface->get_altitude    = bmp280_get_altitude;
    iface->reset_ground_point = bmp280_reset_ground_point;
    iface->destroy         = bmp280_destroy;

    spi->enable(spi, 1);

    // Reset sensor
    bmp280_write_reg(spi, 0xE0, 0xB6);

    // Short delay for reset (using simple loop)
    volatile uint32_t delay = 100000;
    while (delay--);

    // Read ID register to verify presence (should be 0x58)
    uint8_t id = 0;
    bmp280_read_regs(spi, 0xD0, &id, 1);
    if (id != 0x58) {
        // Continue but do not hard-fail to allow simulation/clones compatibility
    }

    // Read calibration parameters (24 bytes starting from 0x88)
    uint8_t calib[24];
    bmp280_read_regs(spi, 0x88, calib, 24);

    context->cal.dig_T1 = (uint16_t)((calib[1] << 8) | calib[0]);
    context->cal.dig_T2 = (int16_t)((calib[3] << 8) | calib[2]);
    context->cal.dig_T3 = (int16_t)((calib[5] << 8) | calib[4]);
    context->cal.dig_P1 = (uint16_t)((calib[7] << 8) | calib[6]);
    context->cal.dig_P2 = (int16_t)((calib[9] << 8) | calib[8]);
    context->cal.dig_P3 = (int16_t)((calib[11] << 8) | calib[10]);
    context->cal.dig_P4 = (int16_t)((calib[13] << 8) | calib[12]);
    context->cal.dig_P5 = (int16_t)((calib[15] << 8) | calib[14]);
    context->cal.dig_P6 = (int16_t)((calib[17] << 8) | calib[16]);
    context->cal.dig_P7 = (int16_t)((calib[19] << 8) | calib[18]);
    context->cal.dig_P8 = (int16_t)((calib[21] << 8) | calib[20]);
    context->cal.dig_P9 = (int16_t)((calib[23] << 8) | calib[22]);

    // Configure CTRL_MEAS (0xF4): osrs_t x1 (0x20), osrs_p x1 (0x04), mode Normal (0x03) = 0x27 (or 0x2F for typical)
    bmp280_write_reg(spi, 0xF4, 0x2F);

    return 1;
}

bmp280_iface *bmp280_iface_get(void) {
    return context ? &context->iface : NULL;
}
