MODULE      := driver

MODULE_SRC  := src/pcd8544.c src/sd_spi.c fs/src/*.c

ifeq ($(HAS_DHT), 1)
MODULE_SRC  += src/dht.c src/sensor_dht.c
endif

ifeq ($(HAS_MPU6050), 1)
MODULE_SRC  += src/mpu6050.c src/sensor_mpu6050.c
endif

ifeq ($(HAS_BMP280), 1)
MODULE_SRC  += src/bmp280.c src/sensor_bmp280.c
endif

GLOBAL_INC  += -I$(MODULE)/

include scripts/make/module.mk
