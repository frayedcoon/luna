LIBS += $(BUILD_DIR)/$(LIB_DIR)/lib$(LIB_NAME).so

LIB_MAP       ?= $(BUILD_DIR)/$(MODULE)/lib$(LIB_NAME).map
LIB_LD_SCRIPT ?= scripts/ld/libluna.ld

ifneq ($(LIB_NAME), syscall)
LIB_LD_FLAGS  ?= -Wl,-T,$(LIB_LD_SCRIPT),--cref,-Map,$(LIB_MAP),-L $(BUILD_DIR)/$(LIB_DIR) -l:libsyscall.so
LIB_DEPS      ?= $(BUILD_DIR)/$(LIB_DIR)/libsyscall.so
else
LIB_LD_FLAGS  ?= -Wl,-T,$(LIB_LD_SCRIPT),--cref,-Map,$(LIB_MAP),-L $(BUILD_DIR)/$(LIB_DIR)
LIB_DEPS      ?=
endif

LIB_CC_FLAGS  := -fPIC -shared -nostartfiles -ffixed-r8 -mno-pic-data-is-text-relative -msingle-pic-base
LIB_CC_FLAGS  += -mpic-register=r9

$(BUILD_DIR)/$(LIB_DIR)/lib$(LIB_NAME).so: LIB_SRC := $(LIB_SRC)
$(BUILD_DIR)/$(LIB_DIR)/lib$(LIB_NAME).so: LIB_LD_FLAGS := $(LIB_LD_FLAGS)
$(BUILD_DIR)/$(LIB_DIR)/lib$(LIB_NAME).so: LIB_CC_FLAGS := $(LIB_CC_FLAGS)
$(BUILD_DIR)/$(LIB_DIR)/lib$(LIB_NAME).so: LIB_FLAGS := $(LIB_FLAGS)

$(BUILD_DIR)/$(LIB_DIR)/lib$(LIB_NAME).so: $(LIB_SRC) $(COMMON_LIB_SRC) $(LIB_DEPS)
	@mkdir -p $(dir $@)
	@echo Compiling $(notdir $@)
	@$(CC) $(CC_FLAGS) $(LIB_CC_FLAGS) $(LIB_LD_FLAGS) $(GLOBAL_INC) $(LIB_SRC) $(COMMON_LIB_SRC) $(LIB_FLAGS) -o $@
	@mkdir -p $(BUILD_DIR)/lib
	@cp $@ $(BUILD_DIR)/lib/
	@$(STRIP) --strip-debug $@
