MODULE      := srv

MODULE_SRC  := src/kernel_api.c

ifeq ($(HAS_SRV_LED), 1)
MODULE_SRC  += src/led.c
endif

ifeq ($(HAS_SRV_SENSOR), 1)
MODULE_SRC  += src/sensor.c
endif

ifeq ($(HAS_SRV_VFS), 1)
MODULE_SRC  += src/vfs.c
endif

ifeq ($(HAS_SRV_ELRS), 1)
MODULE_SRC  += src/elrs.c
endif


include scripts/make/module.mk
