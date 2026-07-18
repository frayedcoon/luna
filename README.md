# 🌙 Luna Kernel

`luna` is a lightweight, experimental kernel written in C for ARM Cortex-M microcontrollers. Designed primarily for self-education and exploration, it features a custom VFS, dynamic linking, and driver support for various STM32 boards.

---

## ✨ Features

- **Dynamic Linking & Loader:** Supports loading ELF shared objects, relocations (`R_ARM_RELATIVE`, `R_ARM_GLOB_DAT`), and thread GOT registration.
- **Memory Management:** Upgraded thread-safe heap allocator with SVC exception routing and cell-splitting optimization.
- **Filesystem:** VFS service with `ext2` filesystem driver support over SDSPI.
- **Interactive Shell:** Debug terminal supporting command history, autocomplete, help descriptions, and custom formatted print outputs.
- **Peripherals & Drivers:**
  - Dynamic I2C recovery (with SWRST and manual SCL pin-toggling)
  - Sensor drivers: `MPU6050` (accelerometer/gyroscope), `BMP280` (pressure/temperature), `DHT`
  - Display drivers: `PCD8544` (Nokia 5110 LCD)

---

## 🛠️ Prerequisites

### Supported Hardware

| Platform | Target Board |
| :--- | :--- |
| **STM32F3** | `NUCLEO-F303RE`, `NUCLEO-F303K8` |
| **STM32F4** | `NUCLEO-F401RE` |

### Required Tools

- **Toolchain:** `arm-none-eabi-gcc` (available on Ubuntu as `gcc-arm-none-eabi`) for cross-compilation.
- **Flashing:** `stlink` (tool to write to the embedded flash memory).
- **Console:** `minicom` (or equivalent serial terminal) for testing via the debug console.

---

## 🚀 Getting Started

### 1. Configure Build Settings

You can customize build variables using `local.mk`. If it doesn't exist, it will be auto-generated from `local.mk.default` on your first build.

### 2. Build the Kernel

To build the default target (`nucleo-stm32f303K8`), simply run:
```bash
make
```
The compiled binary `luna.bin` will be generated in the `build/` directory.

To target a different board, specify the `TARGET` variable:
```bash
make TARGET=nucleo-stm32f401RE
```

> [!NOTE]
> When building for a non-default target board, you must specify the `TARGET` variable with each `make` invocation unless configured in `local.mk`.

---

## 🎯 Make Targets

| Target | Description |
| :--- | :--- |
| `make` / `make all` | Creates the build directory and compiles the kernel binary. |
| `make flash` | Compiles the kernel and flashes it to the connected target device. |
| `make test` | Builds, flashes, and opens a `minicom` serial monitor on the configured device. |
| `make clean` | Cleans the workspace by removing the `build/` directory. |

### Configurable Build Variables

| Variable | Default | Description |
| :--- | :--- | :--- |
| `TARGET` | `nucleo-stm32f303K8` | Target hardware board. |
| `CROSS_TOOL` | `arm-none-eabi-` | Toolchain prefix for the cross-compiler. |
| `SERIAL_DEVICE`| `/dev/ttyACM0` | Serial port device file used by `make test`. |

For example, to run tests on a custom serial device:
```bash
make test SERIAL_DEVICE=/dev/ttyUSB0
```
