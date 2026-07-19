#ifndef SRV_SENSORS_H
#define SRV_SENSORS_H

#include "common/def.h"

/**
 * @brief      set periad of sensor reading
 *
 * @param[in]  seconds  The seconds
 */
void sensors_set_period(const char *sensor_name, uint32_t seconds);

/**
 * @brief      enable/disable sensor by it's name
 *
 * @param      sensor_name  sensor name str
 * @param[in]  enabled      enable/disable flag
 */
void sensors_set_enabled(char *sensor_name, int enabled);

/**
 * @brief      get current sensor read period
 *
 * @return     sensor read period
 */
uint32_t sensors_get_period(const char *sensor_name);

/**
 * @brief      print sensor stats
 *
 * @param      sensor_name  sensor name
 */
void sensors_print_stat(char *sensor_name);

/**
 * @brief      get consecutive failure count of sensor
 *
 * @param      sensor_name  sensor name
 *
 * @return     consecutive failure count
 */
uint32_t sensors_get_fails(const char *sensor_name);

typedef enum sensor_control_t {
    SENSOR_SET_PERIOD   = 0x00,
    SENSOR_SET_ENABLED  = 0x01,
    SENSOR_GET_PERIOD   = 0x02,
    SENSOR_PRINT_STAT   = 0x03,
    SENSOR_GET_FAILS    = 0x04,
    SENSOR_IOCTL        = 0x05,
    SENSOR_GET_LIST     = 0x06,
    SENSOR_GET_IFACE    = 0x07,
} sensor_control;

typedef struct sensor_command_t {
    uint8_t command;
    uint32_t arg1;
    uint32_t arg2;
    char name[16];
} __attribute__((packed)) sensor_command;

typedef struct sensor_list_reply_t {
    uint8_t count;
    char names[8][16];
} sensor_list_reply;

typedef struct sensor_iface_reply_t {
    char name[16];
    int enabled;
    uint32_t period;
    uint32_t fails;
    void *driver_iface;
} sensor_iface_reply;

//! Common sensor control commands (0 - 31)
#define SENSOR_CTRL_GET_DRIVER_IFACE    0
#define SENSOR_CTRL_SHOW_DATA           1

//! Sensor-specific control commands (32+)
#define SENSOR_BMP280_CTRL_RESET_GROUND 32

typedef struct sensor_iface_t {
    void (*init)(struct sensor_iface_t *self);
    int (*read)(struct sensor_iface_t *self);
    int (*ioctl)(struct sensor_iface_t *self, uint32_t cmd, uint32_t arg);
} sensor_iface;

/**
 * @brief      Send control (ioctl) command to a sensor
 *
 * @param      sensor_name  sensor name
 * @param      cmd          ioctl command
 * @param      arg          ioctl argument
 *
 * @return     0 on success, negative error code on failure
 */
int sensors_control(const char *sensor_name, uint32_t cmd, uint32_t arg);

/**
 * @brief      Get a list of all registered sensor names
 *
 * @param[out] names  Buffer to write the names to (up to 8, 16 bytes each)
 *
 * @return     Number of registered sensors
 */
int sensors_get_names(char names[8][16]);

struct sensor_t;

/**
 * @brief      Get a list of all registered sensors
 *
 * @param[out] list   Pointer to store the sensor array pointer
 *
 * @return     Number of registered sensors
 */
int sensors_get_list(const struct sensor_t ***list);

/**
 * @brief      Get a selected sensor's interface pointer
 *
 * @param      name   The sensor name
 *
 * @return     The sensor interface structure pointer, or NULL if not found
 */
const struct sensor_t *sensors_get(const char *name);

typedef struct sensor_t {
    const char *name;
    const sensor_iface *iface;

    uint32_t *period_ptr;
    int *enabled_ptr;
    uint32_t *failures_ptr;
    int *last_read_ptr;
} sensor_t;

extern sensor_t _sensor_start;
extern sensor_t _sensor_end;

#define foreach_sensor(_sensor) for(const sensor_t *_sensor = &_sensor_start; _sensor < &_sensor_end; _sensor++)

#define REGISTER_SENSOR(_name, _iface, _default_period) \
    static uint32_t sensor_period_##_name = _default_period; \
    static int sensor_enabled_##_name = 1; \
    static uint32_t sensor_failures_##_name = 0; \
    static int sensor_last_read_##_name = 0; \
    static const sensor_t sensor_##_name __attribute__((used, section(".sensor.dev." #_name))) = { \
        .name = #_name, \
        .iface = _iface, \
        .period_ptr = &sensor_period_##_name, \
        .enabled_ptr = &sensor_enabled_##_name, \
        .failures_ptr = &sensor_failures_##_name, \
        .last_read_ptr = &sensor_last_read_##_name \
    }

#endif
