ARCH                    := arm
CORE                    := m4
PLATFORM                := stm32
CONTROLLER              := f4

FLASH_TOOL              := st-flash --reset write

FLASH_ADDR              := 0x8000000

HAS_SRV_LED             ?= 1
HAS_SRV_SENSOR          ?= 1
HAS_SRV_VFS             ?= 1
HAS_SRV_ELRS            ?= 0

