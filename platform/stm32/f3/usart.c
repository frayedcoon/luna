#include "platform/usart.h"
#include "arch/core.h"
#include "arch/nvic.h"
#include "kernel/memory.h"
#include "kernel/thread.h"
#include "lib/syscall.h"
#include "kernel/mutex.h"
#include "arch/context.h"

#define OFFSET_CR1   0
#define OFFSET_CR2   1
#define OFFSET_CR3   2
#define OFFSET_BRR   3
#define OFFSET_GTPR  4
#define OFFSET_RTOR  5
#define OFFSET_RQR   6
#define OFFSET_ISR   7
#define OFFSET_ICR   8
#define OFFSET_RDR   9
#define OFFSET_TDR  10

#ifdef HAS_USART1
    usart_iface *usart_iface_1 = NULL;
#endif
#ifdef HAS_USART2
    usart_iface *usart_iface_2 = NULL;
#endif
#ifdef HAS_USART3
    usart_iface *usart_iface_3 = NULL;
#endif
#ifdef HAS_USART4
    usart_iface *usart_iface_4 = NULL;
#endif
#ifdef HAS_USART5
    usart_iface *usart_iface_5 = NULL;
#endif

/**
 * usart interface context
 */
typedef struct usart_ctx_t {
    usart_iface iface;

    gpio_iface *io_iface;
    uint32_t    tx_pin;
    uint32_t    rx_pin;

    char       *buffer;
    uint32_t    buffer_head;
    uint32_t    buffer_tail;
    uint32_t    buffer_size;

    uint32_t   *register_base;

    mutex       tx_mutex;
    mutex       rx_mutex;
} usart_ctx;

/**
 * @brief      get address of usart interface ptr by it's number
 *
 * @param[in]  usart_base  desired usart
 *
 * @return     address of usart interface ptr
 */
static usart_iface **usart_base_to_iface(usart usart_base) {
        switch (usart_base) {
#ifdef HAS_USART1
        case USART1:
            return &usart_iface_1;
#endif
#ifdef HAS_USART2
        case USART2:
            return &usart_iface_2;
#endif
#ifdef HAS_USART3
        case USART3:
            return &usart_iface_3;
#endif
#ifdef HAS_USART4
        case USART4:
            return &usart_iface_4;
#endif
#ifdef HAS_USART5
        case USART5:
            return &usart_iface_5;
#endif
        default:
            break;
    }

    return NULL;
}

/**
 * @brief      free memory allocated for usart interface
 *
 * @param      iface  usart interface
 */
static void usart_destroy(usart_iface *iface) {
    usart_ctx *ctx_ptr = (usart_ctx*) iface;
    usart_iface **iface_ptr =
        usart_base_to_iface((usart) ctx_ptr->register_base);
    usart_ctx **ctx = (usart_ctx**) iface_ptr;

    if ((*ctx)->buffer) {
        cell_free((*ctx)->buffer);
    }

    *ctx = NULL;
}

/**
 * @brief      initialize usart by given configuration
 *
 * @param      iface   usart interface
 * @param[in]  config  usart configuration
 *
 * @return     success of initialization
 */
static int usart_iface_init(usart_iface *iface, const usart_config *config) {
    usart_ctx *ctx = (usart_ctx*) iface;
    if (!ctx || !config) {
        return 0;
    }

    const uint32_t baud_rate_divisor = 32000000 / config->baud_rate;

    ctx->buffer = cell_alloc(config->buffer_size);
    if (!ctx->buffer) {
        return 0;
    }

    ctx->buffer_size  = config->buffer_size;
    ctx->buffer_head  = 0;
    ctx->buffer_tail  = 0;

    ctx->io_iface = gpio_iface_get(config->port);
    if (!ctx->io_iface) {
        return 0;
    }

    ctx->tx_pin = config->tx_pin;
    ctx->rx_pin = config->rx_pin;

    //! init Tx pin
    ctx->io_iface->init(ctx->io_iface, ctx->tx_pin,
        GPIO_OTYPE_PUSH_PULL, GPIO_MODE_AF, GPIO_SPEED_FAST,
            GPIO_PUPD_NO, GPIO_AF7);
    //! init Rx pin
    ctx->io_iface->init(ctx->io_iface, ctx->rx_pin,
        GPIO_OTYPE_PUSH_PULL, GPIO_MODE_AF, GPIO_SPEED_FAST,
            GPIO_PUPD_NO, GPIO_AF7);

    //! set baudrate divisor
    *(ctx->register_base + OFFSET_BRR)  = baud_rate_divisor;
    //! enable receiver/transmitter
    *(ctx->register_base + OFFSET_CR1) |= (BIT(2) | BIT(3));
    //! enable RXNE interrupt
    *(ctx->register_base + OFFSET_CR1) |= BIT(5);
    //! enable usart
    *(ctx->register_base + OFFSET_CR1) |= BIT(0);

    switch ((usart) ctx->register_base) {
#ifdef HAS_USART1
        case USART1:
             nvic_it_enable(IT_USART1);
            break;
#endif
#ifdef HAS_USART2
        case USART2:
             nvic_it_enable(IT_USART2);
            break;
#endif
#ifdef HAS_USART3
        case USART3:
             nvic_it_enable(IT_USART3);
            break;
#endif
#ifdef HAS_USART4
        case USART4:
             nvic_it_enable(IT_USART4);
            break;
#endif
#ifdef HAS_USART5
        case USART5:
             nvic_it_enable(IT_USART5);
            break;
#endif
        default:
            iface->destroy(iface);
            return 0;
    }

    return 1;
}


/**
 * @brief      check TXE usart flag
 *
 * @param      ctx   usart context
 *
 * @return     TXE flag
 */
static int usart_transmitter_available(usart_ctx *ctx) {
    return (*(ctx->register_base + OFFSET_ISR) & BIT(7));
}

/**
 * @brief      put a single charater to usart transmitter
 *
 * @param      iface  usart interface
 * @param[in]  data   character to send
 */
static void usart_putc_unlocked(usart_iface *iface, char data) {
    usart_ctx *ctx = (usart_ctx*) iface;

    while (!usart_transmitter_available(ctx));

    *(ctx->register_base + OFFSET_TDR) = data;

    if (data == '\n') {
        usart_putc_unlocked(iface, '\r');
    }
}

static void usart_putc(usart_iface *iface, char data) {
    usart_ctx *ctx = (usart_ctx*) iface;
    int use_mutex = !is_handler_mode();

    if (use_mutex) {
        mutex_lock(&ctx->tx_mutex);
    }

    usart_putc_unlocked(iface, data);

    if (use_mutex) {
        mutex_unlock(&ctx->tx_mutex);
    }
}

static void usart_nputs(usart_iface *iface, const char *data, uint32_t len) {
    usart_ctx *ctx = (usart_ctx*) iface;
    int use_mutex = !is_handler_mode();

    if (use_mutex) {
        mutex_lock(&ctx->tx_mutex);
    }

    char *data_ptr = (char*) data;
    while (*data_ptr && len--) {
        usart_putc_unlocked(iface, *data_ptr);
        data_ptr++;
    }

    if (use_mutex) {
        mutex_unlock(&ctx->tx_mutex);
    }
}

static void usart_puts(usart_iface *iface, const char *data) {
    usart_ctx *ctx = (usart_ctx*) iface;
    int use_mutex = !is_handler_mode();

    if (use_mutex) {
        mutex_lock(&ctx->tx_mutex);
    }

    char *data_ptr = (char*) data;
    while (*data_ptr) {
        usart_putc_unlocked(iface, *data_ptr);
        data_ptr++;
    }

    if (use_mutex) {
        mutex_unlock(&ctx->tx_mutex);
    }
}

static char usart_getc(usart_iface *iface) {
    usart_ctx *ctx = (usart_ctx*) iface;
    int use_mutex = !is_handler_mode();

    if (use_mutex) {
        mutex_lock(&ctx->rx_mutex);
    }

    while (ctx->buffer_head == ctx->buffer_tail) {
        extern void sv_schedule_routine(void*);
        thread_suspend(thread_get(NULL), iface);
        sv_schedule_routine(NULL);
    }

    char c = ctx->buffer[ctx->buffer_tail];
    ctx->buffer_tail = (ctx->buffer_tail + 1) % ctx->buffer_size;

    if (use_mutex) {
        mutex_unlock(&ctx->rx_mutex);
    }

    return c;
}

/**
 * @brief      check if character queue is non-empty
 */
static int usart_hasc(usart_iface *iface) {
    usart_ctx *ctx = (usart_ctx*) iface;
    return ctx->buffer_head != ctx->buffer_tail;
}

/**
 * @brief      USART interrupt receiver data handler
 */
static int usart_rx_handler(usart_iface *iface) {
    usart_ctx *ctx = (usart_ctx*) iface;
    int ready = 0;

    uint32_t isr = *(ctx->register_base + OFFSET_ISR);
    while ((isr & BIT(5)) || (isr & (BIT(3) | BIT(2) | BIT(1) | BIT(0)))) {
        char input = *(ctx->register_base + OFFSET_RDR);
        if (isr & (BIT(3) | BIT(2) | BIT(1) | BIT(0))) {
            *(ctx->register_base + OFFSET_ICR) = isr & (BIT(3) | BIT(2) | BIT(1) | BIT(0));
        }
        if (isr & BIT(5)) {
            uint32_t next_head = (ctx->buffer_head + 1) % ctx->buffer_size;
            if (next_head != ctx->buffer_tail) {
                ctx->buffer[ctx->buffer_head] = input;
                ctx->buffer_head = next_head;
                ready = 1;
            } else {
                *(ctx->register_base + OFFSET_RQR) |= BIT(3);
            }
        }
        isr = *(ctx->register_base + OFFSET_ISR);
    }

    return ready;
}

/**
 * @brief      allocate usart context and initialize interface pointers
 *
 * @param[in]  usart_base  usart base address
 *
 * @return     usart interface
 */
static usart_iface *usart_iface_create(usart usart_base) {
    usart_ctx *ctx = cell_alloc(sizeof(usart_ctx));
    if (!ctx) {
        return NULL;
    }
    usart_iface *iface = &ctx->iface;

    iface->putc              = usart_putc;
    iface->puts              = usart_puts;
    iface->nputs             = usart_nputs;
    iface->getc              = usart_getc;
    iface->hasc              = usart_hasc;
    iface->rx_handler        = usart_rx_handler;
    iface->destroy           = usart_destroy;


    //! set register base address
    ctx->register_base = (uint32_t*) usart_base;

    ctx->buffer = NULL;
    ctx->io_iface = NULL;

    ctx->tx_mutex.handle = 0;
    ctx->rx_mutex.handle = 0;

    switch (usart_base) {
#ifdef HAS_USART1
        case USART1:
            RCC_APB2ENR |= BIT(14);
            break;
#endif
#ifdef HAS_USART2
        case USART2:
            RCC_APB1ENR |= BIT(17);
            break;
#endif
#ifdef HAS_USART3
        case USART3:
            RCC_APB1ENR |= BIT(18);
            break;
#endif
#ifdef HAS_USART4
        case USART4:
            RCC_APB1ENR |= BIT(19);
            break;
#endif
#ifdef HAS_USART5
        case USART5:
            RCC_APB1ENR |= BIT(20);
            break;
#endif
        default:
            iface->destroy(iface);
            return NULL;
    }
    return iface;
}

usart_iface *usart_iface_get(usart usart_base) {
    return *(usart_base_to_iface(usart_base));
}

void usart_init(usart usart_base, const usart_config *config) {
    usart_iface **usart_iface = usart_base_to_iface(usart_base);

    *usart_iface = usart_iface_create(usart_base);
    if (!*usart_iface) {
        return;
    }
    if (!usart_iface_init(*usart_iface, config)) {
        (*usart_iface)->destroy(*usart_iface);
    }
}
