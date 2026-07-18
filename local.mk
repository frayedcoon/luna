CROSS_TOOL              ?= arm-none-eabi-

TARGET                  ?= nucleo-stm32f401RE

SERIAL_COMMUNICATION    ?= minicom -o -D

SERIAL_DEVICE           ?= /dev/ttyACM1

CMD_EXECUTABLE          ?= 0
