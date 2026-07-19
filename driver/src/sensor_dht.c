#include "srv/sensor.h"
#include "driver/dht.h"
#include "platform/timer.h"
#include "target/cfg.h"
#include "lib/string.h"

static const dht_config dht_sensor_config = {
    .port  = DHT_GPIO_PORT,
    .pin   = DHT_GPIO_PIN,
    .timer = DHT_TIMER
};

static const timer_config tim3_config = {
    .counter_mode = TIMER_COUNTER_MODE_UP,
    .prescaler    = 0x3f,
    .period       = 0xff
};

static void dht_sensor_init(sensor_iface *self) {
    (void)self;
    timer_init(TIM3, &tim3_config);
    dht_init(&dht_sensor_config);
}

static int dht_sensor_read(sensor_iface *self) {
    (void)self;
    dht_iface *iface_dht = dht_iface_get();
    if (iface_dht) {
        return iface_dht->read(iface_dht);
    }
    return 0;
}

static int dht_sensor_ioctl(sensor_iface *self, uint32_t cmd, uint32_t arg) {
    (void)self;
    if (cmd == SENSOR_CTRL_GET_DRIVER_IFACE) {
        void **out_ptr = (void **)arg;
        *out_ptr = dht_iface_get();
        return 0;
    } else if (cmd == SENSOR_CTRL_SHOW_DATA) {
        dht_iface *iface_dht = dht_iface_get();
        if (iface_dht) {
            printf("temperature:   %d C\n"
                   "humidity:      %d %%\n",
                   iface_dht->get_temperature(iface_dht),
                   iface_dht->get_humidity(iface_dht));
            return 0;
        } else {
            printf("DHT driver error\n");
            return -1;
        }
    }
    return -2;
}

static const sensor_iface dht_iface_impl = {
    .init = dht_sensor_init,
    .read = dht_sensor_read,
    .ioctl = dht_sensor_ioctl,
};

REGISTER_SENSOR(dht, &dht_iface_impl, 1000);
