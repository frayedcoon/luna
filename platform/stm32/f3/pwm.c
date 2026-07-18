#include "platform/pwm.h"
#include "kernel/memory.h"
#include "common/common.h"
#include "platform/peripheral.h"

#define OFFSET_CR1     0
#define OFFSET_CR2     1
#define OFFSET_SMCR    2
#define OFFSET_DIER    3
#define OFFSET_SR      4
#define OFFSET_EGR     5
#define OFFSET_CCMR1   6
#define OFFSET_CCMR2   7
#define OFFSET_CCER    8
#define OFFSET_CNT     9
#define OFFSET_PSC    10
#define OFFSET_RCR    11
#define OFFSET_ARR    12
#define OFFSET_CCR1   13
#define OFFSET_CCR2   14
#define OFFSET_CCR3   15
#define OFFSET_CCR4   16
#define OFFSET_BDTR   17

typedef struct {
    pwm_iface iface;
    uint32_t *register_base;
    pwm_channel channel;
    uint32_t pin;
    gpio_port port;
    uint32_t frequency;
} pwm_ctx;

static inline uint32_t get_arr_offset(uint32_t timer_base) {
    if (timer_base == TIM1
#ifdef HAS_TIM8
        || timer_base == TIM8
#endif
#ifdef HAS_TIM20
        || timer_base == TIM20
#endif
    ) {
        return 12;
    }
    return 11;
}

static void pwm_set_frequency(pwm_iface *iface, uint32_t frequency) {
    pwm_ctx *ctx = (pwm_ctx *)iface;
    if (!ctx || frequency == 0) return;

    ctx->frequency = frequency;
    uint32_t timer_clk = CLOCK_FREQ;
    uint32_t target_period = timer_clk / frequency;
    uint32_t prescaler = 0;
    uint32_t period = 0;

    if (target_period <= 65536) {
        prescaler = 0;
        period = target_period - 1;
    } else {
        prescaler = target_period / 65536;
        period = (target_period / (prescaler + 1)) - 1;
    }

    uint32_t arr_offset = get_arr_offset((uint32_t)ctx->register_base);

    *(ctx->register_base + OFFSET_PSC) = prescaler;
    *(ctx->register_base + arr_offset) = period;

    //! reload registers immediately
    *(ctx->register_base + OFFSET_EGR) |= BIT(0);
}

static void pwm_set_pulse(pwm_iface *iface, uint32_t pulse) {
    pwm_ctx *ctx = (pwm_ctx *)iface;
    if (!ctx) return;

    uint32_t arr_offset = get_arr_offset((uint32_t)ctx->register_base);
    uint32_t arr = *(ctx->register_base + arr_offset);
    if (pulse > arr + 1) {
        pulse = arr + 1;
    }

    switch (ctx->channel) {
        case PWM_CHANNEL_1:
            *(ctx->register_base + OFFSET_CCR1) = pulse;
            break;
        case PWM_CHANNEL_2:
            *(ctx->register_base + OFFSET_CCR2) = pulse;
            break;
        case PWM_CHANNEL_3:
            *(ctx->register_base + OFFSET_CCR3) = pulse;
            break;
        case PWM_CHANNEL_4:
            *(ctx->register_base + OFFSET_CCR4) = pulse;
            break;
    }
}

static void pwm_set_duty_cycle(pwm_iface *iface, uint32_t duty_percent) {
    pwm_ctx *ctx = (pwm_ctx *)iface;
    if (!ctx) return;
    if (duty_percent > 100) duty_percent = 100;

    uint32_t arr_offset = get_arr_offset((uint32_t)ctx->register_base);
    uint32_t arr = *(ctx->register_base + arr_offset);
    uint32_t pulse = ((arr + 1) * duty_percent) / 100;
    pwm_set_pulse(iface, pulse);
}

static void pwm_enable(pwm_iface *iface, int enabled) {
    pwm_ctx *ctx = (pwm_ctx *)iface;
    if (!ctx) return;

    uint32_t ccer_bit = 0;
    switch (ctx->channel) {
        case PWM_CHANNEL_1: ccer_bit = BIT(0); break;
        case PWM_CHANNEL_2: ccer_bit = BIT(4); break;
        case PWM_CHANNEL_3: ccer_bit = BIT(8); break;
        case PWM_CHANNEL_4: ccer_bit = BIT(12); break;
    }

    if (enabled) {
        *(ctx->register_base + OFFSET_CCER) |= ccer_bit;
        //! enable counter
        *(ctx->register_base + OFFSET_CR1)  |= BIT(0);
    } else {
        *(ctx->register_base + OFFSET_CCER) &= ~ccer_bit;
    }
}

static void pwm_destroy(pwm_iface *iface) {
    if (!iface) return;
    cell_free(iface);
}

pwm_iface *pwm_init(timer timer_base, pwm_channel channel, const pwm_config *config) {
    //! initialize GPIO pin
    gpio_iface *gpio = gpio_iface_get(config->port);
    if (!gpio) return NULL;

    gpio->init(gpio, config->pin, GPIO_OTYPE_PUSH_PULL, GPIO_MODE_AF, GPIO_SPEED_FAST, GPIO_PUPD_NO, config->af);

    //! enable timer clock
    switch (timer_base) {
#ifdef HAS_TIM1
        case TIM1:
            RCC_APB2ENR |= BIT(11);
            break;
#endif
#ifdef HAS_TIM2
        case TIM2:
            RCC_APB1ENR |= BIT(0);
            break;
#endif
#ifdef HAS_TIM3
        case TIM3:
            RCC_APB1ENR |= BIT(1);
            break;
#endif
#ifdef HAS_TIM4
        case TIM4:
            RCC_APB1ENR |= BIT(2);
            break;
#endif
#ifdef HAS_TIM8
        case TIM8:
            RCC_APB2ENR |= BIT(13);
            break;
#endif
#ifdef HAS_TIM15
        case TIM15:
            RCC_APB2ENR |= BIT(16);
            break;
#endif
#ifdef HAS_TIM16
        case TIM16:
            RCC_APB2ENR |= BIT(17);
            break;
#endif
#ifdef HAS_TIM17
        case TIM17:
            RCC_APB2ENR |= BIT(18);
            break;
#endif
#ifdef HAS_TIM20
        case TIM20:
            RCC_APB2ENR |= BIT(20);
            break;
#endif
        default:
            return NULL;
    }

    //! allocate context
    pwm_ctx *ctx = cell_alloc(sizeof(pwm_ctx));
    if (!ctx) return NULL;

    ctx->iface.set_duty_cycle = pwm_set_duty_cycle;
    ctx->iface.set_pulse      = pwm_set_pulse;
    ctx->iface.set_frequency  = pwm_set_frequency;
    ctx->iface.enable         = pwm_enable;
    ctx->iface.destroy        = pwm_destroy;

    ctx->register_base = (uint32_t *)timer_base;
    ctx->channel       = channel;
    ctx->pin           = config->pin;
    ctx->port          = config->port;

    //! configure CCMRx for PWM Mode 1 and preload enable
    uint32_t tmp_ccmr;
    switch (channel) {
        case PWM_CHANNEL_1:
            tmp_ccmr = *(ctx->register_base + OFFSET_CCMR1);
            tmp_ccmr &= ~0x00FF;
            tmp_ccmr |= (6 << 4) | (1 << 3);
            *(ctx->register_base + OFFSET_CCMR1) = tmp_ccmr;
            break;
        case PWM_CHANNEL_2:
            tmp_ccmr = *(ctx->register_base + OFFSET_CCMR1);
            tmp_ccmr &= ~0xFF00;
            tmp_ccmr |= (6 << 12) | (1 << 11);
            *(ctx->register_base + OFFSET_CCMR1) = tmp_ccmr;
            break;
        case PWM_CHANNEL_3:
            tmp_ccmr = *(ctx->register_base + OFFSET_CCMR2);
            tmp_ccmr &= ~0x00FF;
            tmp_ccmr |= (6 << 4) | (1 << 3);
            *(ctx->register_base + OFFSET_CCMR2) = tmp_ccmr;
            break;
        case PWM_CHANNEL_4:
            tmp_ccmr = *(ctx->register_base + OFFSET_CCMR2);
            tmp_ccmr &= ~0xFF00;
            tmp_ccmr |= (6 << 12) | (1 << 11);
            *(ctx->register_base + OFFSET_CCMR2) = tmp_ccmr;
            break;
    }

    //! enable auto-reload preload
    *(ctx->register_base + OFFSET_CR1) |= BIT(7);

    //! set frequency and reset pulse
    pwm_set_frequency(&ctx->iface, config->frequency);
    pwm_set_pulse(&ctx->iface, 0);

    //! enable main output for advanced timer
    if (timer_base == TIM1 || timer_base == TIM8 || timer_base == TIM20) {
        *(ctx->register_base + OFFSET_BDTR) |= BIT(15);
    }

    return &ctx->iface;
}
