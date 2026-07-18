#include "platform/i2c.h"
#include "kernel/memory.h"
#include "common/log.h"

#ifdef LOG_ERR
#undef LOG_ERR
#define LOG_ERR(...) (void)0
#endif

typedef struct i2c_regs_t {
    uint32_t cr1;
    uint32_t cr2;
    uint32_t oar1;
    uint32_t oar2;
    uint32_t dr;
    uint32_t sr1;
    uint32_t sr2;
    uint32_t ccr;
    uint32_t trise;
    uint32_t fltr;
} i2c_regs;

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
    uint32_t speed;

    i2c_regs *regs;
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

static gpio_af i2c_get_pin_af(uint32_t pin) {
    if (pin == 3) {
        return GPIO_AF9;
    }
    return GPIO_AF4;
}

static int i2c_check_errors(i2c_ctx *ctx) {
    if (!ctx) return 0;
    uint32_t sr1 = ctx->regs->sr1;
    int has_error = 0;
    if (sr1 & BIT(10)) {
        LOG_ERR("I2C ACK Failure (NACK)");
        //! Clear AF
        ctx->regs->sr1 &= ~BIT(10);
        has_error = 1;
    }
    if (sr1 & BIT(8)) {
        LOG_ERR("I2C Bus Error");
        //! Clear BERR
        ctx->regs->sr1 &= ~BIT(8);
        has_error = 1;
    }
    if (sr1 & BIT(9)) {
        LOG_ERR("I2C Arbitration Lost");
        //! Clear ARLO
        ctx->regs->sr1 &= ~BIT(9);
        has_error = 1;
    }
    if (sr1 & BIT(14)) {
        LOG_ERR("I2C Timeout Error");
        //! Clear TIMEOUT
        ctx->regs->sr1 &= ~BIT(14);
        has_error = 1;
    }
    
    // Disable peripheral first (PE = 0) to ensure SWRST is guaranteed to succeed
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
    
    // Reconfigure SCL & SDA pins back to I2C AF mode
    ctx->io_iface->init(ctx->io_iface, ctx->scl_pin, GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, i2c_get_pin_af(ctx->scl_pin));
    ctx->io_iface->init(ctx->io_iface, ctx->sda_pin, GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, i2c_get_pin_af(ctx->sda_pin));

    // Software reset the I2C block via SWRST (fully resets the internal state machine)
    //! Set SWRST
    ctx->regs->cr1 |= BIT(15);
    volatile uint32_t delay = 10000;
    while (delay--);
    //! Clear SWRST
    ctx->regs->cr1 &= ~BIT(15);

    // Delay to allow SCL and SDA lines to physically rise to 3.3V before enabling PE
    delay = 10000;
    while (delay--);

    // Restore CR2 (42 MHz)
    ctx->regs->cr2 &= ~0x3F;
    ctx->regs->cr2 |= 42;

    // Restore CCR and TRISE based on stored speed
    if (ctx->speed <= 100000) {
        ctx->regs->ccr = 210;
        ctx->regs->trise = 43;
    } else {
        ctx->regs->ccr = BIT(15) | 35;
        ctx->regs->trise = 13;
    }

    // Enable I2C peripheral back
    ctx->regs->cr1 |= BIT(0);

    return has_error;
}

static int i2c_transmit(i2c_iface *iface, uint8_t addr, const uint8_t *data, uint32_t len) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx) return -1;

    //! Enable ACK
    ctx->regs->cr1 |= BIT(10);
    //! Generate START
    ctx->regs->cr1 |= BIT(8);

    if (wait_flag_set(&ctx->regs->sr1, BIT(0)) < 0) {
        LOG_ERR("I2C transmit START timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
        i2c_check_errors(ctx);
        return -1;
    }

    //! Address + W
    ctx->regs->dr = (addr << 1);

    if (wait_flag_set(&ctx->regs->sr1, BIT(1)) < 0) {
        LOG_ERR("I2C transmit ADDR timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
        i2c_check_errors(ctx);
        return -1;
    }

    volatile uint32_t temp = ctx->regs->sr1;
    temp = ctx->regs->sr2;
    (void)temp;

    for (uint32_t i = 0; i < len; i++) {
        if (wait_flag_set(&ctx->regs->sr1, BIT(7)) < 0) {
            LOG_ERR("I2C transmit TXE timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }
        ctx->regs->dr = data[i];
    }

    if (wait_flag_set(&ctx->regs->sr1, BIT(2)) < 0) {
        LOG_ERR("I2C transmit BTF timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
        i2c_check_errors(ctx);
        return -1;
    }
    //! Generate STOP
    ctx->regs->cr1 |= BIT(9);

    return 0;
}

static int i2c_receive(i2c_iface *iface, uint8_t addr, uint8_t *data, uint32_t len) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx || len == 0) return -1;

    //! Enable ACK
    ctx->regs->cr1 |= BIT(10);
    //! Generate START
    ctx->regs->cr1 |= BIT(8);

    if (wait_flag_set(&ctx->regs->sr1, BIT(0)) < 0) {
        LOG_ERR("I2C receive START timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
        i2c_check_errors(ctx);
        return -1;
    }

    //! Address + R
    ctx->regs->dr = (addr << 1) | 1;

    if (wait_flag_set(&ctx->regs->sr1, BIT(1)) < 0) {
        LOG_ERR("I2C receive ADDR timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
        i2c_check_errors(ctx);
        return -1;
    }

    if (len == 1) {
        //! Disable ACK
        ctx->regs->cr1 &= ~BIT(10);
        volatile uint32_t temp = ctx->regs->sr1;
        temp = ctx->regs->sr2;
        (void)temp;

        //! Generate STOP
        ctx->regs->cr1 |= BIT(9);
        if (wait_flag_set(&ctx->regs->sr1, BIT(6)) < 0) {
            LOG_ERR("I2C receive RXNE timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }
        data[0] = ctx->regs->dr;
    } else {
        volatile uint32_t temp = ctx->regs->sr1;
        temp = ctx->regs->sr2;
        (void)temp;

        for (uint32_t i = 0; i < len; i++) {
            if (i == len - 1) {
                //! Disable ACK
                ctx->regs->cr1 &= ~BIT(10);
                //! Generate STOP
                ctx->regs->cr1 |= BIT(9);
            }
            if (wait_flag_set(&ctx->regs->sr1, BIT(6)) < 0) {
                LOG_ERR("I2C receive RXNE timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
                i2c_check_errors(ctx);
                return -1;
            }
            data[i] = ctx->regs->dr;
        }
    }

    return 0;
}

static int i2c_write_read(i2c_iface *iface, uint8_t addr, const uint8_t *tx_buf, uint32_t tx_len, uint8_t *rx_buf, uint32_t rx_len) {
    i2c_ctx *ctx = (i2c_ctx*) iface;
    if (!ctx) return -1;

    if (tx_len > 0) {
        //! Enable ACK
        ctx->regs->cr1 |= BIT(10);
        //! Generate START
        ctx->regs->cr1 |= BIT(8);
        if (wait_flag_set(&ctx->regs->sr1, BIT(0)) < 0) {
            LOG_ERR("I2C write_read START timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }

        //! Address + W
        ctx->regs->dr = (addr << 1);
        if (wait_flag_set(&ctx->regs->sr1, BIT(1)) < 0) {
            LOG_ERR("I2C write_read ADDR timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }

        volatile uint32_t temp = ctx->regs->sr1;
        temp = ctx->regs->sr2;
        (void)temp;

        for (uint32_t i = 0; i < tx_len; i++) {
            if (wait_flag_set(&ctx->regs->sr1, BIT(7)) < 0) {
                LOG_ERR("I2C write_read TXE timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
                i2c_check_errors(ctx);
                return -1;
            }
            ctx->regs->dr = tx_buf[i];
        }
        if (wait_flag_set(&ctx->regs->sr1, BIT(2)) < 0) {
            LOG_ERR("I2C write_read BTF timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }
    }

    if (rx_len > 0) {
        //! Enable ACK
        ctx->regs->cr1 |= BIT(10);
        //! Generate START
        ctx->regs->cr1 |= BIT(8);
        if (wait_flag_set(&ctx->regs->sr1, BIT(0)) < 0) {
            LOG_ERR("I2C write_read rx START timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }

        //! Address + R
        ctx->regs->dr = (addr << 1) | 1;
        if (wait_flag_set(&ctx->regs->sr1, BIT(1)) < 0) {
            LOG_ERR("I2C write_read rx ADDR timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
            i2c_check_errors(ctx);
            return -1;
        }

        if (rx_len == 1) {
            //! Disable ACK
            ctx->regs->cr1 &= ~BIT(10);
            volatile uint32_t temp = ctx->regs->sr1;
            temp = ctx->regs->sr2;
            (void)temp;

            //! Generate STOP
            ctx->regs->cr1 |= BIT(9);
            if (wait_flag_set(&ctx->regs->sr1, BIT(6)) < 0) {
                LOG_ERR("I2C write_read rx RXNE timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
                i2c_check_errors(ctx);
                return -1;
            }
            rx_buf[0] = ctx->regs->dr;
        } else {
            volatile uint32_t temp = ctx->regs->sr1;
            temp = ctx->regs->sr2;
            (void)temp;

            for (uint32_t i = 0; i < rx_len; i++) {
                if (i == rx_len - 1) {
                    //! Disable ACK
                    ctx->regs->cr1 &= ~BIT(10);
                    //! Generate STOP
                    ctx->regs->cr1 |= BIT(9);
                }
                if (wait_flag_set(&ctx->regs->sr1, BIT(6)) < 0) {
                    LOG_ERR("I2C write_read rx RXNE timeout, SR1=0x%x, SR2=0x%x", ctx->regs->sr1, ctx->regs->sr2);
                    i2c_check_errors(ctx);
                    return -1;
                }
                rx_buf[i] = ctx->regs->dr;
            }
        }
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

static i2c_iface *i2c_iface_create(i2c i2c_base) {
    i2c_ctx *ctx = cell_alloc(sizeof(i2c_ctx));
    if (!ctx) return NULL;

    i2c_iface *iface = &ctx->iface;
    iface->enable     = i2c_enable;
    iface->transmit   = i2c_transmit;
    iface->receive    = i2c_receive;
    iface->write_read = i2c_write_read;
    iface->destroy    = i2c_destroy;

    ctx->regs = (i2c_regs*) i2c_base;

    switch (i2c_base) {
#ifdef HAS_I2C1
        case I2C1:
            RCC_APB1ENR |= BIT(21);
            RCC_APB1RSTR |= BIT(21);
            RCC_APB1RSTR &= ~BIT(21);
            break;
#endif
#ifdef HAS_I2C2
        case I2C2:
            RCC_APB1ENR |= BIT(22);
            RCC_APB1RSTR |= BIT(22);
            RCC_APB1RSTR &= ~BIT(22);
            break;
#endif
#ifdef HAS_I2C3
        case I2C3:
            RCC_APB1ENR |= BIT(23);
            RCC_APB1RSTR |= BIT(23);
            RCC_APB1RSTR &= ~BIT(23);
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
    ctx->speed   = config->speed;

    // Configure SCL & SDA as Open-Drain Alternate Function with pull-up
    ctx->io_iface->init(ctx->io_iface, ctx->scl_pin,
        GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, i2c_get_pin_af(ctx->scl_pin));
    ctx->io_iface->init(ctx->io_iface, ctx->sda_pin,
        GPIO_OTYPE_OPEN_DRAIN, GPIO_MODE_AF, GPIO_SPEED_HIGH, GPIO_PUPD_UP, i2c_get_pin_af(ctx->sda_pin));

    // Disable peripheral for configuration
    ctx->regs->cr1 &= ~BIT(0);

    // Configure CR2 with APB1 frequency (42 MHz)
    ctx->regs->cr2 &= ~0x3F;
    ctx->regs->cr2 |= 42;

    // Configure clock speed CCR and rise time TRISE
    if (config->speed <= 100000) {
        // Standard Mode (100kHz)
        // CCR = 42000000 / (2 * 100000) = 210
        ctx->regs->ccr &= ~(BIT(15) | BIT(14) | 0xFFF);
        ctx->regs->ccr |= 210;
        // TRISE = 42 + 1 = 43
        ctx->regs->trise = 43;
    } else {
        // Fast Mode (400kHz) - Duty cycle 2:1
        // CCR = 42000000 / (3 * 400000) = 35
        ctx->regs->ccr &= ~(BIT(15) | BIT(14) | 0xFFF);
        //! F/S = 1, CCR = 35
        ctx->regs->ccr |= BIT(15) | 35;
        // TRISE = 42 * 300 / 1000 + 1 = 13
        ctx->regs->trise = 13;
    }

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
