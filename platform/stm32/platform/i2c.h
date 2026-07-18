#ifndef PLATFORM_I2C_H
#define PLATFORM_I2C_H

#include "common/common.h"
#include "target/cfg.h"
#include "platform/peripheral.h"
#include "platform/gpio.h"

#ifndef I2C3_BASE
#ifdef I2C3
#define I2C3_BASE I2C3
#endif
#endif

/**
 * I2C base registers enumeration
 */
typedef enum i2c_t {
#ifdef HAS_I2C1
    I2C1 = I2C1_BASE
    ,
#endif
#ifdef HAS_I2C2
    I2C2 = I2C2_BASE
    ,
#endif
#ifdef HAS_I2C3
    I2C3 = I2C3_BASE
#endif
} i2c;

typedef enum i2c_speed_t {
    I2C_SPEED_STANDARD = 100000,
    I2C_SPEED_FAST     = 400000,
} i2c_speed;

/**
 * I2C interface
 */
typedef struct i2c_iface_t {
    /**
     * @brief      enable/disable I2C interface
     *
     * @param      iface    I2C interface
     * @param[in]  enable   enable flag
     */
    void (*enable)(struct i2c_iface_t *iface, int enable);
    /**
     * @brief      transmit data to slave
     *
     * @param      iface  I2C interface
     * @param[in]  addr   7-bit slave address
     * @param[in]  data   buffer to be sent
     * @param[in]  len    buffer length
     *
     * @return     0 in case of success, otherwise negative
     */
    int  (*transmit)(struct i2c_iface_t *iface, uint8_t addr, const uint8_t *data, uint32_t len);
    /**
     * @brief      receive data from slave
     *
     * @param      iface  I2C interface
     * @param[in]  addr   7-bit slave address
     * @param[in]  data   buffer to store received data
     * @param[in]  len    number of bytes to be read
     *
     * @return     0 in case of success, otherwise negative
     */
    int  (*receive)(struct i2c_iface_t *iface, uint8_t addr, uint8_t *data, uint32_t len);
    /**
     * @brief      combined write and read transaction (repeated start)
     *
     * @param      iface   I2C interface
     * @param[in]  addr    7-bit slave address
     * @param[in]  tx_buf  buffer to write
     * @param[in]  tx_len  write buffer length
     * @param[in]  rx_buf  buffer to read
     * @param[in]  rx_len  read buffer length
     *
     * @return     0 in case of success, otherwise negative
     */
    int  (*write_read)(struct i2c_iface_t *iface, uint8_t addr, const uint8_t *tx_buf, uint32_t tx_len, uint8_t *rx_buf, uint32_t rx_len);
    /**
     * @brief      deallocate/deinitialize interface
     *
     * @param      iface  I2C interface
     */
    void  (*destroy)(struct i2c_iface_t *iface);
} i2c_iface;

/**
 * I2C configuration struct
 */
typedef struct i2c_config_t {
    i2c_speed     speed;
    gpio_port     port;
    uint32_t      scl_pin;
    uint32_t      sda_pin;
} i2c_config;

/**
 * @brief      get I2C interface by its base
 *
 * @param[in]  i2c_base  I2C base address
 *
 * @return     I2C interface
 */
i2c_iface *i2c_iface_get(i2c i2c_base);

/**
 * @brief      initialize I2C by given configuration
 *
 * @param[in]  i2c_base  I2C base address
 * @param[in]  config    I2C configuration
 */
void i2c_init(i2c i2c_base, const i2c_config *config);

#endif
