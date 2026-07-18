MODULE         := arch

MODULE_SRC     := $(ARCH)/$(CORE)/src/*.c

GLOBAL_INC     += -I$(MODULE)/$(ARCH)/$(CORE)

COMMON_LIB_SRC += $(MODULE)/$(ARCH)/$(CORE)/src/lib.c

include scripts/make/module.mk
