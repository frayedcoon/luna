#ifndef SRV_LED_H
#define SRV_LED_H

#include "common/common.h"

/**
 * @brief      enable/disable led
 *
 * @param[in]  enabled      enable/disable flag (1 to enable, 0 to disable)
 *
 * @return     0 on success, negative on error
 */
int led_set_enabled(int enabled);

#endif
