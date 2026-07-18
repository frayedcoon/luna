EXES := $(EXES) $(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME)

EXE_ENTRY     ?= main
EXE_MAP       ?= $(BUILD_DIR)/$(MODULE)/$(EXE_NAME).map
EXE_LD_SCRIPT ?= scripts/ld/exe.ld

EXE_LD_FLAGS  ?= -Wl,-pie,-export-dynamic,-T,$(EXE_LD_SCRIPT),--cref,-Map,$(EXE_MAP) -L $(BUILD_DIR)/$(LIB_DIR)

EXE_CC_FLAGS  := -fPIE -shared -nostartfiles -ffixed-r8 -mno-pic-data-is-text-relative -msingle-pic-base -e $(EXE_ENTRY)
EXE_CC_FLAGS  += -mpic-register=r9

$(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME): EXE_SRC := $(EXE_SRC)
$(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME): EXE_ENTRY := $(EXE_ENTRY)
$(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME): EXE_LD_FLAGS := $(EXE_LD_FLAGS)
$(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME): EXE_CC_FLAGS := $(EXE_CC_FLAGS)
$(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME): LIB_FLAGS := $(LIB_FLAGS)

$(BUILD_DIR)/$(BIN_DIR)/$(EXE_NAME): $(EXE_SRC) $(LIBS)
	@mkdir -p $(dir $@)
	@echo Compiling $(notdir $@)
	@$(CC) $(CC_FLAGS) $(EXE_CC_FLAGS) $(EXE_LD_FLAGS) $(GLOBAL_INC) $(LIB_FLAGS) $(EXE_SRC) -o $@