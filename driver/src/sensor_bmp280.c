#include "srv/sensor.h"
#include "driver/bmp280.h"
#include "target/cfg.h"
#include "lib/string.h"

static const bmp280_config bmp_sensor_config = {
    .spi_base = BMP280_SPI,
    .port     = BMP280_PORT,
    .cs_pin   = BMP280_CS_PIN,
    .sck_pin  = BMP280_SCK_PIN,
    .miso_pin = BMP280_MISO_PIN,
    .mosi_pin = BMP280_MOSI_PIN
};

static void bmp280_sensor_init(sensor_iface *self) {
    (void)self;
    bmp280_init(&bmp_sensor_config);
}

static int bmp280_sensor_read(sensor_iface *self) {
    (void)self;
    bmp280_iface *iface_bmp = bmp280_iface_get();
    if (iface_bmp) {
        return iface_bmp->read(iface_bmp);
    }
    return 0;
}

static int bmp280_sensor_ioctl(sensor_iface *self, uint32_t cmd, uint32_t arg) {
    (void)self; (void)arg;
    if (cmd == SENSOR_CTRL_GET_DRIVER_IFACE) {
        void **out_ptr = (void **)arg;
        *out_ptr = bmp280_iface_get();
        return 0;
    } else if (cmd == SENSOR_BMP280_CTRL_RESET_GROUND) {
        bmp280_iface *iface_bmp = bmp280_iface_get();
        if (iface_bmp) {
            iface_bmp->reset_ground_point(iface_bmp);
            return 0;
        }
        return -1;
    } else if (cmd == SENSOR_CTRL_SHOW_DATA) {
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
            return 0;
        } else {
            printf("BMP280 driver error\n");
            return -1;
        }
    }
    return -2;
}

static const sensor_iface bmp280_iface_impl = {
    .init = bmp280_sensor_init,
    .read = bmp280_sensor_read,
    .ioctl = bmp280_sensor_ioctl,
};

REGISTER_SENSOR(bmp280, &bmp280_iface_impl, 20);
