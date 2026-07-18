#include "platform/i2c.h"
#include "kernel/memory.h"
#include "common/log.h"

#ifdef LOG_ERR
#undef LOG_ERR
#define LOG_ERR(...) (void)0
#endif

typedef struct i2c_regs_f3_t {
    uint32_t cr1;
    uint32_t cr2;
    uint32_t oar1;
    uint32_t oar2;
    uint32_t timingr;
    uint32_t timeoutr;
    uint32_t isr;
    uint32_t icr;
    uint32_t pecr;
    uint32_t rxdr;
    uint32_t txdr;
} i2c_regs_f3;

#ifdef HAS_I2C1
    i2c_iface *i2c_iface_1 = NULL;
#endif
#ifdef HAS_I2C2
    i2c_iface *i2c_iface_2 = NULL;
#endif
#ifdef HAS_I2C3
    i2c_iface *i2c_iface_3 = NULL;
#endif

typedef struct i2c_ctx_t {
    i2c_iface iface;

    gpio_iface *io_iface;

    gpio_port port;
    uint32_t scl_pin;
    uint32_t sda_pin;

    i2c_regs_f3 *regs;
    uint32_t     clock_source_hz;
} i2c_ctx;

#define I2C_TIMEOUT 100000

static i2c_iface **i2c_base_to_iface(i2c i2c_base) {
    switch (i2c_base) {
#ifdef HAS_I2C1
        case I2C1:
            return &i2c_iface_1;
#endif
#ifdef HAS_I2C2
        case I2C2:
            return &i2c_iface_2;
#endif
#ifdef HAS_I2C3
        case I2C3:
            return &i2c_iface_3;
#endif
        default:
            break;
    }
    return NULL;
}

static int wait_flag_set(volatile uint32_t *reg, uint32_t bit) {
    uint32_t timeout = I2C_TIMEOUT;
    while (!(*reg & bit)) {
        if (--timeout == 0) return -1;
    }
    return 0;
}

static int i2c_check_errors(i2c_ctx *ctx) {
    if (!ctx) return 0;
    uint32_t isr = ctx->regs->isr;
    int has_error = 0;
    if (isr & BIT(4)) {
        LOG_ERR("I2C ACK Failure (NACK)");
        //! Clear NACKCF
        ctx->regs->icr = BIT(4);
        has_error = 1;
    }
    if (isr & BIT(8)) {
        LOG_ERR("I2C Bus Error");
        //! Clear BERRCF
        ctx->regs->icr = BIT(8);
        has_error = 1;
    }
    if (isr & BIT(9)) {
        LOG_ERR("I2C Arbitration Lost");
        //! Clear ARLOCF
        ctx->regs->icr = BIT(9);
        has_error = 1;
    }
    if (isr & BIT(12)) {
        LOG_ERR("I2C Timeout");
        //! Clear TIMEOUTCF
        ctx->regs->icr = BIT(12);
        has_error = 1;
    }

    // Soft reset the I2C peripheral to clear any locked state machine/bus lines
    //! PE = 0 (disable)
    ctx->regs->cr1 &= ~BIT(0);

    // Perform manual SCL toggling bus recovery to clear stuck slave SDA lines
    ctx->io_iface->init(ctx->io_iface, ctx->scl_pin, GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_OUTPUT, GPIO_SPEED_HIGH, GPIO_PUPD_UP, GPIO_AF0);
    ctx->io_iface->init(ctx->io_iface, ctx->sda_pin, GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_INPUT, GPIO_SPEED_HIGH, GPIO_PUPD_UP, GPIO_AF0);
    
    for (int i = 0; i < 9; i++) {
        if (ctx->io_iface->read(ctx->io_iface, ctx->sda_pin)) {
            break;
        }
        ctx->io_iface->write(ctx->io_iface, ctx->scl_pin, 0);
        volatile uint32_t toggle_delay = 500;
        while (toggle_delay--);
        ctx->io_iface->write(ctx->io_iface, ctx->scl_pin, 1);
        toggle_delay = 500;
        while (toggle_delay--);
    }
    
    // Reconfigure SCL & SDA pins back to I2C AF4 mode
    ctx->io_iface->init(ctx->io_iface, ctx->scl_pin, GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, GPIO_AF4);
    ctx->io_iface->init(ctx->io_iface, ctx->sda_pin, GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, GPIO_AF4);

    volatile uint32_t delay = 10000;
    while (delay--);
    //! PE = 1 (enable)
    ctx->regs->cr1 |= BIT(0);

    return has_error;
}

static int i2c_transmit(i2c_iface *iface, uint8_t addr, const uint8_t *data, uint32_t len) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx) return -1;

    uint32_t timeout = I2C_TIMEOUT;
    while (ctx->regs->isr & BIT(15)) {
        if (--timeout == 0) {
            LOG_ERR("I2C transmit BUSY timeout");
            return -1;
        }
    }

    // Configure CR2: SADD = (addr << 1), NBYTES = len, START = 1, AUTOEND = 1
    ctx->regs->cr2 = ((uint32_t)addr << 1) | (len << 16) | BIT(13) | BIT(25);

    for (uint32_t i = 0; i < len; i++) {
        if (wait_flag_set(&ctx->regs->isr, BIT(1)) < 0) {
            LOG_ERR("I2C transmit TXIS timeout");
            i2c_check_errors(ctx);
            return -1;
        }
        ctx->regs->txdr = data[i];
    }

    if (wait_flag_set(&ctx->regs->isr, BIT(5)) < 0) {
        LOG_ERR("I2C transmit STOPF timeout");
        i2c_check_errors(ctx);
        return -1;
    }
    //! Clear STOPF
    ctx->regs->icr = BIT(5);

    return 0;
}

static int i2c_receive(i2c_iface *iface, uint8_t addr, uint8_t *data, uint32_t len) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx || len == 0) return -1;

    uint32_t timeout = I2C_TIMEOUT;
    while (ctx->regs->isr & BIT(15)) {
        if (--timeout == 0) {
            LOG_ERR("I2C receive BUSY timeout");
            return -1;
        }
    }

    // Configure CR2: SADD = (addr << 1), NBYTES = len, RD_WRN = 1, START = 1, AUTOEND = 1
    ctx->regs->cr2 = ((uint32_t)addr << 1) | (len << 16) | BIT(10) | BIT(13) | BIT(25);

    for (uint32_t i = 0; i < len; i++) {
        if (wait_flag_set(&ctx->regs->isr, BIT(2)) < 0) {
            LOG_ERR("I2C receive RXNE timeout");
            i2c_check_errors(ctx);
            return -1;
        }
        data[i] = (uint8_t)ctx->regs->rxdr;
    }

    if (wait_flag_set(&ctx->regs->isr, BIT(5)) < 0) {
        LOG_ERR("I2C receive STOPF timeout");
        i2c_check_errors(ctx);
        return -1;
    }
    //! Clear STOPF
    ctx->regs->icr = BIT(5);

    return 0;
}

static int i2c_write_read(i2c_iface *iface, uint8_t addr, const uint8_t *tx_buf, uint32_t tx_len, uint8_t *rx_buf, uint32_t rx_len) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx) return -1;

    uint32_t timeout = I2C_TIMEOUT;
    while (ctx->regs->isr & BIT(15)) {
        if (--timeout == 0) {
            LOG_ERR("I2C write_read BUSY timeout");
            return -1;
        }
    }

    if (tx_len > 0) {
        // Configure CR2: SADD = (addr << 1), NBYTES = tx_len, START = 1, AUTOEND = 0 (no stop)
        ctx->regs->cr2 = ((uint32_t)addr << 1) | (tx_len << 16) | BIT(13);

        for (uint32_t i = 0; i < tx_len; i++) {
            if (wait_flag_set(&ctx->regs->isr, BIT(1)) < 0) {
                LOG_ERR("I2C write_read TXIS timeout");
                i2c_check_errors(ctx);
                return -1;
            }
            ctx->regs->txdr = tx_buf[i];
        }

        if (wait_flag_set(&ctx->regs->isr, BIT(6)) < 0) {
            LOG_ERR("I2C write_read TC timeout");
            i2c_check_errors(ctx);
            return -1;
        }
    }

    if (rx_len > 0) {
        // Configure CR2: SADD = (addr << 1), NBYTES = rx_len, RD_WRN = 1, START = 1, AUTOEND = 1
        ctx->regs->cr2 = ((uint32_t)addr << 1) | (rx_len << 16) | BIT(10) | BIT(13) | BIT(25);

        for (uint32_t i = 0; i < rx_len; i++) {
            if (wait_flag_set(&ctx->regs->isr, BIT(2)) < 0) {
                LOG_ERR("I2C write_read rx RXNE timeout");
                i2c_check_errors(ctx);
                return -1;
            }
            rx_buf[i] = (uint8_t)ctx->regs->rxdr;
        }

        if (wait_flag_set(&ctx->regs->isr, BIT(5)) < 0) {
            LOG_ERR("I2C write_read rx STOPF timeout");
            i2c_check_errors(ctx);
            return -1;
        }
        //! Clear STOPF
        ctx->regs->icr = BIT(5);
    }

    return 0;
}

static void i2c_enable(struct i2c_iface_t *iface, int enable) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx) return;

    if (enable) {
        ctx->regs->cr1 |= BIT(0);
    } else {
        ctx->regs->cr1 &= ~BIT(0);
    }
}

static void i2c_destroy(i2c_iface *iface) {
    i2c_ctx *ctx_ptr = (i2c_ctx*) iface;
    if (ctx_ptr) {
        i2c_iface **iface_ptr = i2c_base_to_iface((i2c) ctx_ptr->regs);
        if (iface_ptr && *iface_ptr == iface) {
            cell_free(iface);
            *iface_ptr = NULL;
        }
    }
}

static uint32_t i2c_get_timingr(uint32_t i2c_clk, uint32_t speed_hz) {
    uint32_t presc = 0;
    while ((i2c_clk / (presc + 1)) > 8000000 && presc < 15) {
        presc++;
    }
    uint32_t f_clk = i2c_clk / (presc + 1);

    uint32_t sclh, scll, scldel, sdadel;
    if (speed_hz <= 100000) {
        //! 4.0 us
        sclh = (f_clk * 40) / 10000000;
        //! 4.7 us
        scll = (f_clk * 47) / 10000000;
        //! 1.0 us
        scldel = (f_clk * 10) / 10000000;
        sdadel = 0;
    } else {
        //! 0.6 us
        sclh = (f_clk * 6) / 10000000;
        //! 1.3 us
        scll = (f_clk * 13) / 10000000;
        //! 0.3 us
        scldel = (f_clk * 3) / 10000000;
        sdadel = 0;
    }

    if (sclh > 0) sclh--;
    if (scll > 0) scll--;
    if (scldel > 0) scldel--;

    return (presc << 28) | (scldel << 20) | (sdadel << 16) | (sclh << 8) | scll;
}

static i2c_iface *i2c_iface_create(i2c i2c_base) {
    i2c_ctx *ctx = cell_alloc(sizeof(i2c_ctx));
    if (!ctx) return NULL;

    i2c_iface *iface = &ctx->iface;
    iface->enable     = i2c_enable;
    iface->transmit   = i2c_transmit;
    iface->receive    = i2c_receive;
    iface->write_read = i2c_write_read;
    iface->destroy    = i2c_destroy;

    ctx->regs = (i2c_regs_f3*) i2c_base;

    switch (i2c_base) {
#ifdef HAS_I2C1
        case I2C1:
            RCC_APB1ENR |= BIT(21);
            RCC_APB1RSTR |= BIT(21);
            RCC_APB1RSTR &= ~BIT(21);
            //! I2C1 defaults to HSI (8 MHz)
            ctx->clock_source_hz = 8000000;
            break;
#endif
#ifdef HAS_I2C2
        case I2C2:
            RCC_APB1ENR |= BIT(22);
            RCC_APB1RSTR |= BIT(22);
            RCC_APB1RSTR &= ~BIT(22);
            //! I2C2 defaults to APB1 clock (32 MHz)
            ctx->clock_source_hz = 32000000;
            break;
#endif
#ifdef HAS_I2C3
        case I2C3:
            RCC_APB1ENR |= BIT(30);
            RCC_APB1RSTR |= BIT(30);
            RCC_APB1RSTR &= ~BIT(30);
            //! I2C3 defaults to APB1 clock (32 MHz)
            ctx->clock_source_hz = 32000000;
            break;
#endif
        default:
            iface->destroy(iface);
            return NULL;
    }

    return iface;
}

static int i2c_iface_init(i2c_iface *iface, const i2c_config *config) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx || !config) return 0;

    ctx->io_iface = gpio_iface_get(config->port);
    if (!ctx->io_iface) return 0;

    ctx->scl_pin = config->scl_pin;
    ctx->sda_pin = config->sda_pin;

    // Configure SCL & SDA as Open-Drain Alternate Function AF4 with pull-up
    ctx->io_iface->init(ctx->io_iface, ctx->scl_pin,
        GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, GPIO_AF4);
    ctx->io_iface->init(ctx->io_iface, ctx->sda_pin,
        GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, GPIO_AF4);

    // Disable peripheral for configuration
    ctx->regs->cr1 &= ~BIT(0);

    // Set communication speed timing register
    ctx->regs->timingr = i2c_get_timingr(ctx->clock_source_hz, config->speed);

    return 1;
}

i2c_iface *i2c_iface_get(i2c i2c_base) {
    i2c_iface **iface = i2c_base_to_iface(i2c_base);
    return iface ? *iface : NULL;
}

void i2c_init(i2c i2c_base, const i2c_config *config) {
    i2c_iface **iface_ptr = i2c_base_to_iface(i2c_base);
    if (!iface_ptr || *iface_ptr) return;

    *iface_ptr = i2c_iface_create(i2c_base);
    if (!*iface_ptr) return;

    if (!i2c_iface_init(*iface_ptr, config)) {
        (*iface_ptr)->destroy(*iface_ptr);
        *iface_ptr = NULL;
    }
}
