MODULE      := srv

MODULE_SRC  := src/kernel_api.c src/led.c src/sensor.c src/vfs.c

include scripts/make/module.mk
