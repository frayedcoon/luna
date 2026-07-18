MODULE         := common

MODULE_SRC     := src/common.c

include scripts/make/module.mk

COMMON_LIB_SRC += common/src/sys.c
