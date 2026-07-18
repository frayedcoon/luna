#ifndef PLATFORM_PWM_H
#define PLATFORM_PWM_H

#include "platform/gpio.h"
#include "platform/timer.h"

typedef enum {
    PWM_CHANNEL_1 = 1,
    PWM_CHANNEL_2 = 2,
    PWM_CHANNEL_3 = 3,
    PWM_CHANNEL_4 = 4
} pwm_channel;

typedef struct pwm_config_t {
    gpio_port    port;          // GPIO Port (e.g. GPIOA)
    uint32_t     pin;           // GPIO Pin number (e.g. 5)
    gpio_af      af;            // Alternate Function mapping (e.g. GPIO_AF1)
    uint32_t     frequency;     // Frequency in Hz
} pwm_config;

typedef struct pwm_iface_t {
    /**
     * @brief      Set duty cycle as percentage (0 to 100)
     */
    void (*set_duty_cycle)(struct pwm_iface_t *iface, uint32_t duty_percent);

    /**
     * @brief      Set raw pulse value (CCR register value)
     */
    void (*set_pulse)(struct pwm_iface_t *iface, uint32_t pulse);

    /**
     * @brief      Set frequency of PWM
     */
    void (*set_frequency)(struct pwm_iface_t *iface, uint32_t frequency);

    /**
     * @brief      Enable or disable PWM channel output
     */
    void (*enable)(struct pwm_iface_t *iface, int enabled);

    /**
     * @brief      Free PWM interface
     */
    void (*destroy)(struct pwm_iface_t *iface);
} pwm_iface;

/**
 * @brief      Initialize a PWM channel on a specific timer
 *
 * @param[in]  timer_base  Timer register base (e.g. TIM2)
 * @param[in]  channel     Timer channel (e.g. PWM_CHANNEL_1)
 * @param[in]  config      PWM configuration
 *
 * @return     pwm_iface pointer or NULL on failure
 */
pwm_iface *pwm_init(timer timer_base, pwm_channel channel, const pwm_config *config);

#endif
