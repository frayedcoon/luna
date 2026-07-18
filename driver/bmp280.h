#ifndef DRIVER_BMP280_H
#define DRIVER_BMP280_H

#include "common/common.h"
#include "platform/spi.h"

typedef struct bmp280_iface_t {
    /**
     * @brief      read data from bmp280 sensor
     *
     * @param      iface  bmp280 driver interface
     *
     * @return     1 on success, 0 on failure
     */
    int (*read)(struct bmp280_iface_t *iface);
    /**
     * @brief      get last valid temperature value
     *
     * @param      iface  bmp280 driver interface
     *
     * @return     temperature value in hundredths of a degree Celsius (e.g. 2500 for 25.00 C)
     */
    int32_t (*get_temperature)(struct bmp280_iface_t *iface);
    /**
     * @brief      get last valid pressure value
     *
     * @param      iface  bmp280 driver interface
     *
     * @return     pressure value in Pascals (Pa)
     */
    uint32_t (*get_pressure)(struct bmp280_iface_t *iface);
    /**
     * @brief      deallocate bmp280 driver context
     *
     * @param      iface  bmp280 driver interface
     */
    int32_t (*get_altitude)(struct bmp280_iface_t *iface);
    void (*reset_ground_point)(struct bmp280_iface_t *iface);
    void (*destroy)(struct bmp280_iface_t *iface);
} bmp280_iface;

/**
 * bmp280 driver configuration
 */
typedef struct bmp280_config_t {
    spi           spi_base;
    gpio_port     port;
    uint32_t      cs_pin;
    uint32_t      sck_pin;
    uint32_t      miso_pin;
    uint32_t      mosi_pin;
} bmp280_config;

/**
 * @brief      get bmp280 driver interface
 *
 * @return     bmp280 driver interface if initialized, otherwise NULL
 */
bmp280_iface *bmp280_iface_get(void);

/**
 * @brief      initialize bmp280 driver
 *
 * @param[in]  config  bmp280 driver configuration
 *
 * @return     1 on success, 0 on failure
 */
int bmp280_init(const bmp280_config *config);

#endif
