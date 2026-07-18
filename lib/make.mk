MODULE      := lib

MODULE_SRC  := src/font.c src/list.c src/parser.c src/string.c src/libsyscall.c

include scripts/make/module.mk

LIB_NAME := syscall
LIB_SRC  := lib/src/libsyscall.c
include scripts/make/lib.mk

LIB_NAME := string
LIB_SRC  := lib/src/libstring.c
LIB_FLAGS := -l:libsyscall.so
include scripts/make/lib.mk

LIB_NAME := vfs
LIB_SRC  := lib/src/libvfs.c
LIB_FLAGS := -l:libsyscall.so -l:libstring.so
include scripts/make/lib.mk

LIB_NAME := sensor
LIB_SRC  := lib/src/libsensor.c
LIB_FLAGS := -l:libsyscall.so -l:libstring.so
include scripts/make/lib.mk

LIB_NAME := led
LIB_SRC  := lib/src/libled.c
LIB_FLAGS := -l:libsyscall.so -l:libstring.so
include scripts/make/lib.mk

lib: $(LIBS)
