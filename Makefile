-include local.mk
include scripts/make/init.mk

local.mk:
	cp local.mk.default local.mk

.DEFAULT_GOAL := all

.PHONY : all
all : $(PROJECT_BINARY) image

$(PROJECT_BINARY) : $(GLOBAL_OBJS) exe
	@echo Linking $(PROJECT_BINARY)
	@$(LD) $(GLOBAL_OBJS) $(LD_FLAGS) -o $(PROJECT_ELF)
	@$(OC) -O binary $(OC_FLAGS) $(PROJECT_ELF) $(PROJECT_BINARY)

lib: $(LIBS)

exe: $(EXES) lib

fs: exe lib

.PHONY : image
image: exe lib
	@echo Creating rootfs image: $(ROOTFS)
	@mkdir -p $(BUILD_DIR)
	@truncate -s 258M $(ROOTFS)
	@echo "2048,," | sfdisk $(ROOTFS) &> /dev/null
	@truncate -s 256M $(BUILD_DIR)/part_ext2.img
	@mke2fs -b 4096 -F -t ext2 $(BUILD_DIR)/part_ext2.img &> /dev/null
	@debugfs -w -R "mkdir bin" $(BUILD_DIR)/part_ext2.img &> /dev/null
	@debugfs -w -R "mkdir lib" $(BUILD_DIR)/part_ext2.img &> /dev/null
	@for f in $(BUILD_DIR)/$(BIN_DIR)/*; do \
		if [ -f "$$f" ]; then \
			debugfs -w -R "write $$f bin/$$(basename $$f)" $(BUILD_DIR)/part_ext2.img &> /dev/null; \
		fi; \
	done
	@for f in $(BUILD_DIR)/$(LIB_DIR)/*; do \
		if [ -f "$$f" ]; then \
			debugfs -w -R "write $$f lib/$$(basename $$f)" $(BUILD_DIR)/part_ext2.img &> /dev/null; \
		fi; \
	done
	@dd if=$(BUILD_DIR)/part_ext2.img of=$(ROOTFS) bs=512 seek=2048 conv=notrunc &> /dev/null
	@rm -f $(BUILD_DIR)/part_ext2.img
	@echo Successfully created MBR partitioned SD image: $(ROOTFS)

.PHONY : kernel
kernel : $(PROJECT_BINARY)

.PHONY : test
test : flush
	@$(SERIAL_COMMUNICATION) $(SERIAL_DEVICE)

.PHONY : flush
flush : $(PROJECT_BINARY)
	@$(FLASH_TOOL) $(PROJECT_BINARY) $(FLASH_ADDR) &> /dev/null

.PHONY : clean
clean:
	@rm -rf $(BUILD_DIR)

.PHONY : dump
dump : $(PROJECT_BINARY)
	$(OD) -d $(PROJECT_ELF) > $(PROJECT_DUMP)
	less $(PROJECT_DUMP)

