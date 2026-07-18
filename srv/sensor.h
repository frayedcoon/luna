#ifndef SRV_SENSORS_H
#define SRV_SENSORS_H

#include "common/common.h"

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

/**
 * @brief      reset reference ground pressure to current pressure
 *
 * @param      sensor_name  sensor name
 */
void sensors_reset_ground(const char *sensor_name);

#endif
