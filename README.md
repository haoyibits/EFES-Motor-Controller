# Motor Monitor - STM32F407VGT6 Embedded System

A bare-metal STM32F407VGT6 motor monitoring system designed for embedded systems learning and experimentation, implemented with pure register-level programming.

## Project Overview

This is a comprehensive motor monitoring solution featuring real-time current sensing, encoder feedback, user interface, and UART communication. The project demonstrates bare-metal embedded programming techniques with direct register manipulation for optimal performance.

## Hardware Platform

- **MCU**: STM32F407VGT6 (ARM Cortex-M4, 168MHz)
- **Motor Control**: Direction control + enable output
- **Sensing**: Hall encoder position feedback + current monitoring
- **Current Detection**: ADC-DMA based real-time sampling
- **User Interface**: 4-button input + OLED display (I2C)
- **Communication**: UART interface for FPGA data exchange
- **Zynq PL reference design**: SystemVerilog UART parser and PWM generator in [`Zynq7020/`](Zynq7020/)
- **Debug Interface**: SEGGER RTT real-time terminal

## Core Features

### 🔧 Pure Register Programming
- No STM32 HAL/LL library dependencies
- Direct register manipulation for optimal performance
- Complete low-level driver implementation

### ⚡ Real-time Performance
- ADC-DMA continuous sampling (~500kHz)
- 1ms SysTick time base system
- Event-driven architecture with fast response

### 📱 Rich User Interface
- Multi-level menu system
- OLED graphics display with font support
- Button + encoder input handling
- Real-time parameter monitoring

### 🛡️ Safety Features
- Current threshold protection
- Emergency stop capability
- State machine safety switching

### Core Modules

#### 1. Board Support Package (BSP)
- **Files**: `Software/platform/inc/bsp.h`, `Software/platform/src/bsp.c`
- **Function**: Hardware initialization, pin configuration, system clock setup
- **Features**: Unified hardware abstraction interface

#### 2. Register-based Driver Layer
- **Location**: `Software/drivers/mcu/` (on-chip peripherals), `Software/drivers/devices/` (board-level devices)
- **Modules**: GPIO, ADC, DMA, TIM, UART, I2C, SPI; SSD1309, W25Q128, button, encoder
- **Features**: Direct register operations, no HAL dependencies

#### 3. Event Processing System
- **Files**: `Software/platform/inc/event.h`, `Software/platform/src/event.c`
- **Function**: Motor control state machine, button handling, periodic monitoring
- **Architecture**: Main loop polling with interrupt-triggered events

#### 4. OLED UI Library
- **Location**: `Software/drivers/oled_ui_core/`
- **Features**: Multi-level menus, graphics rendering, Chinese font support
- **Interface**: I2C communication, button + encoder input

## Hardware Configuration

### Pin Assignment

![Project Pinmap](Document/Photo/project_pinmap.png)

### Clock Configuration

- **System Clock**: 168MHz (HSE 8MHz + PLL)
- **APB1**: 42MHz (Timers, UART, I2C)
- **APB2**: 84MHz (ADC, GPIO)
- **SysTick**: 1ms time base

### Critical ADC-DMA Sequence

The ADC-DMA initialization requires a specific sequence:
1. Configure DMA before ADC
2. Enable DMA stream before ADC
3. Set ADC_CR2_DDS bit for continuous DMA requests
4. Start ADC conversion last



## Safety Features

### Current Protection
- Real-time current monitoring
- Configurable threshold alarms
- Automatic power-off protection

### System Monitoring
- Watchdog timer
- System status checks
- Exception handling

### User Safety
- Emergency stop button
- Clear status indicators
- Operation confirmation mechanisms

## Software Timer Architecture

The project implements an excellent software timer system using SysTick that serves as the foundation for all periodic tasks.

### Timer System Design

**Core Components**:
- **SysTick Timer**: 1ms interrupt frequency with minimal ISR overhead
- **Software Timer Structure**: Lightweight timer objects with auto-reload capability
- **Event-driven Architecture**: Main loop polling with timer expiration checks

**Architecture Principles**:
- **Fast ISR**: SysTick handler contains only `system_tick_ms++`
- **Deferred Processing**: Complex logic in main loop handlers
- **Priority Ordering**: Critical tasks execute before UI updates

## OLED UI Library

The project includes an advanced OLED UI library with comprehensive menu-driven interface capabilities:

### Key Features

1. **Multi-level Menu System**: Hierarchical navigation with breadcrumbs
2. **Rich Graphics Engine**: Multiple font sizes, Chinese character support
3. **Input System**: 4-button navigation with encoder support
4. **Display Features**: 128x64 SSD1306/SH1106 OLED support

## Reference Documents

The ST documents below are not stored in this repository. Download them from the
[STM32F407VG documentation page](https://www.st.com/en/microcontrollers-microprocessors/stm32f407vg.html#documentation)
and place them in `Document/Reference_Manual/` (git-ignored):

- **RM0090**: STM32F405/415, STM32F407/417, STM32F427/437 and STM32F429/439 reference manual
- **DM00037051**: STM32F405xx / STM32F407xx datasheet
- **AN4899**: STM32 microcontroller GPIO hardware settings and low-power consumption

## Version History

- **v2.0**: Restructured project architecture, added OLED UI library
- **v1.5**: Optimized ADC-DMA performance, stable release
- **v1.0**: Basic motor control and monitoring functionality

## Contributing

This is haoyibits' personal learning project. To contribute:

1. Fork the repository
2. Create a feature branch
3. Submit code changes
4. Create a Pull Request

### Git Configuration

This project is licensed under the MIT License - see the LICENSE file for details.

## OpenOCD Programming and Debugging

The default configuration targets a DAPLink/CMSIS-DAP probe connected to the MCU
over SWD. Connect `SWDIO`, `SWCLK`, `GND`, and the target reference voltage (`3.3V`);
connecting `NRST` is recommended for recovering firmware that changes the clock
or enters a low-power mode.

Required command-line tools:

- `arm-none-eabi-gcc` and `arm-none-eabi-gdb`
- CMake and Ninja
- OpenOCD 0.12 or later

Build and program from a terminal:

```bash
cd Software
cmake --preset debug
cmake --build --preset debug
cmake --build --preset debug --target flash
```

To erase the whole internal flash:

```bash
cmake --build --preset debug --target erase
```

For a command-line debug session, use two terminals. Start the OpenOCD GDB
server in the first terminal:

```bash
cd Software
openocd -f openocd/daplink.cfg
```

Then connect GDB in the second terminal:

```bash
cd Software
arm-none-eabi-gdb build/debug/motor_monitor.elf
```

At the GDB prompt:

```gdb
target extended-remote localhost:3333
monitor reset halt
load
break main
continue
```

In VS Code, install the recommended **Cortex-Debug** extension, open this
repository root, select `STM32F407: DAPLink + OpenOCD`, and press `F5`.
The debugger builds the Debug preset, starts OpenOCD, programs the ELF, and
stops at `main` automatically. VS Code also provides the visible tasks
`固件：构建`, `固件：下载`, and `固件：调试服务器`.

The default probe configuration is in `Software/openocd/daplink.cfg`; an ST-Link
alternative remains in `Software/openocd/stlink.cfg`. To use another probe,
configure CMake with `-DOPENOCD_CONFIG=/absolute/path/to/your.cfg`.


*A complete development platform designed for embedded systems learning*
