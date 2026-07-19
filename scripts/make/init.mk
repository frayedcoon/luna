PROJECT                 := luna

SCRIPT_DIR              := scripts
BUILD_DIR               := build

CC                       := $(CROSS_TOOL)gcc
AS                       := $(CROSS_TOOL)as
LD                       := $(CROSS_TOOL)ld
OC                       := $(CROSS_TOOL)objcopy
OD                       := $(CROSS_TOOL)objdump
STRIP                    := $(CROSS_TOOL)strip

PROJECT_BINARY           := $(BUILD_DIR)/$(PROJECT).bin
PROJECT_ELF              := $(BUILD_DIR)/$(PROJECT).elf
PROJECT_MAP              := $(BUILD_DIR)/$(PROJECT).map
PROJECT_DUMP             := $(BUILD_DIR)/$(PROJECT).dump

TARGET_DIR               := target/$(TARGET)

GLOBAL_SRCS              :=
GLOBAL_OBJS              :=

LIBS                     :=

COMMON_SRC               :=

COMMON_LIB_SRC           :=

GLOBAL_INC               := -I.

BIN_DIR                  := rootfs/bin
LIB_DIR                  := rootfs/lib

ROOTFS                   := $(BUILD_DIR)/fs_$(PROJECT).img

-include $(TARGET_DIR)/target.mk

ifneq ($(wildcard local.mk),)
ifeq ($(wildcard $(TARGET_DIR)/target.mk),)
$(error Target configuration for '$(TARGET)' not found)
endif
endif

include $(SCRIPT_DIR)/make/common.mk

LIB_FLAGS               := $(foreach lib, $(LIBS),$(patsubst lib%.so,-l%,$(notdir $(lib))))

KEEP_SECTIONS           := dynsym rel.plt dynstr rel.dyn dynamic
OC_FLAGS                := $(addprefix '--keep-section=.', $(KEEP_SECTIONS))

LD_SCRIPT               := $(SCRIPT_DIR)/ld/$(TARGET).ld

TERMINAL_HISTORY_SIZE   ?= 10

KERNEL_CC_FLAGS         := -ffixed-r9 -ffixed-r8 -DKERNEL=1 -DTERMINAL_HISTORY_SIZE=$(TERMINAL_HISTORY_SIZE)

CC_FLAGS                := -mcpu=cortex-$(CORE) -mthumb -g -ffreestanding \
                           -std=c23 -fomit-frame-pointer -Werror -fno-plt -mlong-calls \
                           -Wall -Wextra -mfloat-abi=soft -mapcs-frame \
                           -mlittle-endian -specs=nosys.specs -ffunction-sections

ifeq ($(HAS_DHT), 1)
CC_FLAGS                += -DHAS_DHT=1
endif

ifeq ($(HAS_MPU6050), 1)
CC_FLAGS                += -DHAS_MPU6050=1
endif

ifeq ($(HAS_BMP280), 1)
CC_FLAGS                += -DHAS_BMP280=1
endif

ifeq ($(HAS_SRV_LED), 1)
CC_FLAGS                += -DHAS_SRV_LED=1
endif

ifeq ($(HAS_SRV_SENSOR), 1)
CC_FLAGS                += -DHAS_SRV_SENSOR=1
endif

ifeq ($(HAS_SRV_VFS), 1)
CC_FLAGS                += -DHAS_SRV_VFS=1
endif

ifeq ($(HAS_SRV_ELRS), 1)
CC_FLAGS                += -DHAS_SRV_ELRS=1
endif


LD_FLAGS                := -T $(LD_SCRIPT) --cref \
                           -Map $(PROJECT_MAP)

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	@echo Compiling $<
	@$(CC) $(CC_FLAGS) $(KERNEL_CC_FLAGS) $(GLOBAL_INC) -c $< -o $@ -save-temps