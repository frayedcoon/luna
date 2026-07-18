MODULE      := utils

MODULE_SRC  := src/cd.c src/lcd.c src/threads.c src/test.c src/log.c

CMD_EXECUTABLE ?= 0

ifeq ($(CMD_EXECUTABLE), 0)
MODULE_SRC  += src/cat.c src/echo.c src/help.c src/led.c src/ls.c src/mkdir.c src/pony.c src/sensor.c src/sleep.c src/pwd.c
endif

include scripts/make/module.mk

ifeq ($(CMD_EXECUTABLE), 1)
BIN_DIR := rootfs/bin
LIB_FLAGS := -l:libsyscall.so -l:libstring.so -l:libvfs.so -l:libsensor.so -l:libled.so

EXE_NAME  := cat
EXE_SRC   := utils/src/cat.c
EXE_ENTRY := cat_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := echo
EXE_SRC   := utils/src/echo.c
EXE_ENTRY := echo_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := help
EXE_SRC   := utils/src/help.c
EXE_ENTRY := help_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := led
EXE_SRC   := utils/src/led.c
EXE_ENTRY := led_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := ls
EXE_SRC   := utils/src/ls.c
EXE_ENTRY := ls_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := mkdir
EXE_SRC   := utils/src/mkdir.c
EXE_ENTRY := mkdir_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := pony
EXE_SRC   := utils/src/pony.c
EXE_ENTRY := pony_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := sensor
EXE_SRC   := utils/src/sensor.c
EXE_ENTRY := sensor_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := sleep
EXE_SRC   := utils/src/sleep.c
EXE_ENTRY := sleep_cmd_handler
include scripts/make/exe.mk

EXE_NAME  := pwd
EXE_SRC   := utils/src/pwd.c
EXE_ENTRY := pwd_cmd_handler
include scripts/make/exe.mk

endif
