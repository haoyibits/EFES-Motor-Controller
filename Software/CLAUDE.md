# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is a bare-metal STM32F407VGT6 motor monitoring system. The project is designed for embedded systems learning and experimentation without HAL or LL libraries - only pure C with register-level programming.

## Build System

This project uses CMake with ARM GCC toolchain:

```bash
# Configure build (from project root)
cmake -B build

# Build the project
cmake --build build

# Alternative: use make in build directory
cd build && make
```

Build outputs:
- `motor_monitor.elf` - Main executable
- `motor_monitor.hex` - Intel HEX format for programming
- `motor_monitor.bin` - Binary format
- `motor_monitor.map` - Memory map file

## Architecture

### Core Structure
- **Bare-metal approach**: No HAL/LL libraries, direct register programming
- **Modular design**: Hardware drivers in `drivers/register_base/`
- **Event-driven**: Main loop handles scanning and event processing
- **Real-time monitoring**: ADC-DMA for continuous current sensing

### Key Components

1. **Board Support Package (BSP)**: `inc/bsp.h`, `src/bsp.c`
   - Central hardware configuration
   - System initialization sequence
   - Hardware pin definitions

2. **Register-based Drivers**: `drivers/register_base/`
   - Low-level hardware abstraction
   - Each peripheral has separate .h/.c files
   - Direct register manipulation for optimal performance

3. **Event System**: `inc/event.h`, `src/event.c`
   - Motor control state machine
   - Button handling
   - Periodic scanning and monitoring

4. **Main Application**: `src/main.c`
   - Simple initialization and main loop
   - SEGGER RTT debug output

### Hardware Configuration

**Target MCU**: STM32F407VGT6
- Clock: Configurable HSI (16MHz) or HSE (8MHz external crystal)
- Motor control: Motor enable + direction pins (PB0, PB1, PE7)
- Encoder: Quadrature encoder on TIM2 (PA2, PA3)
- Current sensing: ADC1 with DMA on PA0
- User interface: 4 buttons on PE9-PE12
- Communication: UART2 on PD5/PD6 for FPGA interface
- OLED Display: I2C-based SSD1306 for user interface
- Debug: SEGGER RTT for real-time terminal

**Critical ADC-DMA Sequence**: The ADC-DMA initialization requires a specific sequence:
1. Configure DMA before ADC
2. Enable DMA stream before ADC
3. Set ADC_CR2_DDS bit for continuous DMA requests
4. Start ADC conversion last

### File Organization

See `ARCHITECTURE.md` for the dependency-direction rules; this is the current
on-disk layout (kept in sync with the repo, not aspirational):

Top-level directory names are `snake_case`; the driver-library internals under
`drivers/oled_ui_core/` and `drivers/cmsis/` keep their upstream casing since
they are vendored/adapted, not project-authored.

```
inc/, src/              # Entry point + top-level adapter layer
├── main.c              # Entry point
├── bsp.h/.c            # Board support package: init sequencing, pin wiring
├── event.h/.c          # Button scan, software timers, app event dispatch
├── irq.h/.c            # Hardware ISRs (minimal — SysTick just ticks)
├── motor.h/.c          # Motor control/protection state machine
├── syscall.c, sysmem.c # Newlib system call stubs

application/            # Hardware-independent application policy layer
├── inc/, src/
│   ├── app_event_queue.h/.c      # Ring buffer used to move work off ISRs
│   ├── motor_state.h/.c          # Motor runtime state
│   ├── motor_config_service.h/.c # Config load/save transaction, flash I/O
│   ├── motor_ui_model.h/.c       # Motor config <-> UI view-model mapping;
│   │                              #   motor_ui_notify_* wraps the popups so
│   │                              #   event.c never touches UI internals
│   └── ui_menu.h/.c               # Menu tree, windows, popups, and the
│                                  #   callbacks that wire them to the motor
│                                  #   domain (project-specific, not vendored)

communication/           # STM32 <-> FPGA link
└── inc/, src/fpga_protocol.h/.c  # UART framing/parsing for the Zynq link

drivers/register_base/   # Register-level MCU peripheral drivers (no HAL/LL)
├── inc/                # One header per peripheral
└── src/                # One implementation per peripheral, returns DriverStatus

drivers/oled_ui_core/    # Vendored/adapted OLED menu UI framework (generic,
│                        #   project-agnostic — no motor/application includes)
├── Driver/Hardware_Driver/  # OLED_driver (SSD1306/1309 I/O) + OLED_UI_Driver (HW glue)
├── Driver/Software_Driver/  # OLED.c (framebuffer/drawing) + OLED_Fonts
└── OLED_UI/                 # OLED_UI.c: generic MenuPage/MenuItem/Window engine

drivers/cmsis/            # ARM CMSIS + STM32F407 device files
└── RTT/                  # SEGGER RTT debug output

tests/host/                # Host-side unit tests (app event queue, encoder,
                            #   fpga_protocol) — buildable off-target
```

**Layering rule enforced above**: the concrete menu tree and its callbacks
(`ui_menu.h/.c`) live in `application/`, not inside the vendored
`drivers/oled_ui_core/` library — that directory stays generic and reusable.
`application/src/motor_ui_model.c` is the only file allowed to call into
`ui_menu.h`. `src/event.c` (the top-level dispatcher) calls
`motor_ui_notify_overcurrent_fault()` / `_restarting()` / `_max_restarts_reached()`
instead of the `Show*Popup()` functions directly, so swapping the UI library
never requires touching `event.c`.

## Development Workflow

1. **Modify hardware drivers** in `drivers/register_base/` for new peripherals
2. **Update BSP configuration** in `bsp.h`/`bsp.c` for pin assignments
3. **Add event handlers** in `event.c` for new functionality
4. **Use SEGGER RTT** for debug output instead of printf
5. **Test with build** after any changes to ensure compilation

## Git Configuration

This is haoyibits' personal project. All commits must use the following identity:
- **Name**: haoyibits
- **Email**: haoyi.chen@studenti.polito.it

When creating commits, always ensure they are authored by the project owner, not AI assistants. The local Git configuration has been set to use the correct identity.

## Debug and Monitoring

- **SEGGER RTT**: Real-time terminal output (Channel 0)
- **Current monitoring**: 200-sample ADC buffer with DMA
- **Encoder feedback**: Position and speed calculation
- **Button states**: Debounced input handling

## Important Notes

- **No HAL dependency**: All drivers are register-based implementations
- **Real-time constraints**: ADC sampling at ~500kHz, avoid blocking operations
- **Power efficiency**: Designed for continuous monitoring applications
- **Safety features**: Current threshold protection, emergency stop capability
- **Comments requirement**: When you need to add comments, it should be in english with doxygen style comments.

## OLED UI Library

The project includes an advanced OLED UI library located in `drivers/oled_ui_core/` that provides comprehensive menu-driven interface capabilities.

### OLED_UI_Core Architecture

**Library Structure**: `drivers/oled_ui_core/`
```
Driver/
├── Hardware_Driver/    # Low-level OLED communication
│   ├── OLED_driver.h/c     # SSD1306/SH1106 drivers with SPI support
│   └── OLED_UI_Driver.h/c  # Hardware abstraction layer
└── Software_Driver/    # Graphics and text rendering
    ├── OLED.h/c           # Display buffer and drawing functions
    └── OLED_Fonts.h/c     # Font rendering system

OLED_UI/               # High-level UI framework (generic engine only —
└── OLED_UI.h/c           #   menu system and event handling)
```

Project-specific menu data (the actual menu tree, windows, popups, and their
callbacks) lives in `application/inc/ui_menu.h` and `application/src/ui_menu.c`,
not inside this vendored library — see the File Organization section above.

### Key Features

1. **Multi-level Menu System**
   - Hierarchical menu navigation with breadcrumbs
   - Configurable menu items with icons and actions
   - Smooth scrolling animations and transitions
   - Support for radio buttons, functions, and submenus

2. **Rich Graphics Engine**
   - Multiple font sizes (8px, 12px, 16px, 20px)
   - Chinese character support with mixed text rendering
   - Geometric shapes: rectangles, circles, triangles, arcs
   - Bitmap image display with area clipping
   - 3D cube rendering capabilities

3. **Input System**
   - 4-button navigation (Up/Down/Enter/Back)
   - Encoder support for smooth selection
   - Long press detection with customizable timing
   - Interrupt-based input handling via Timer1

4. **Display Features**
   - 128x64 SSD1306/SH1106 OLED support
   - Double-buffered rendering for smooth updates
   - Dark/Light mode switching
   - Brightness control
   - Partial screen updates for efficiency


   
### Migration Benefits

- **Feature-rich UI**: Professional menu system with animations
- **Proven codebase**: Mature library with extensive graphics capabilities
- **Consistent architecture**: Maintains separation between hardware and software layers
- **Performance optimized**: Double-buffered rendering and partial updates

## Software Timer Architecture

The project implements an excellent software timer system using SysTick that serves as the foundation for all periodic tasks.

### Timer System Design

**Core Components**:
- **SysTick Timer**: 1ms interrupt frequency with minimal ISR overhead
- **Software Timer Structure**: Lightweight timer objects with auto-reload capability
- **Event-driven Architecture**: Main loop polling with timer expiration checks

**File Organization**:
```
drivers/register_base/
├── systick.h/c           # Core SysTick implementation (1ms base)
src/
├── irq.c                 # Hardware interrupt handlers (minimal processing)
├── event.c               # Application event handlers (business logic)
└── main.c                # Main loop scheduling (scan_check)
```


### Architecture Principles

**Interrupt Handling**:
- **Fast ISR**: SysTick handler contains only `system_tick_ms++`
- **Deferred Processing**: Complex logic in main loop handlers
- **Priority Ordering**: Critical tasks execute before UI updates

**Code Organization**:
- **irq.c**: Hardware interrupt responses only
- **event.c**: Application logic and state management  
- **Separation of Concerns**: Clear distinction between hardware and software layers

## OLED UI Library Usage

The project integrates a professional OLED UI library for motor monitoring interface, providing a complete menu-driven user experience.

### Motor Monitor UI Design

**Main Interface (Tile-based Navigation)**:
- **Motor Settings** - PWM duty cycle, enable/disable, direction control
- **Overcurrent Protection** - Current limit settings and protection enable
- **Device Info** - Hardware specifications and system information

### UI Architecture

**File Structure**:
```
drivers/oled_ui_core/       # Vendored, project-agnostic UI engine
├── Driver/
│   ├── Hardware_Driver/    # Low-level OLED communication (I2C-based)
│   └── Software_Driver/    # Graphics engine and font rendering
└── OLED_UI/               # OLED_UI.h/c: core UI engine and menu system

application/                # Project-specific menu content
├── inc/ui_menu.h
└── src/ui_menu.c           # Motor monitor menu tree, windows, popups
```

### Menu System Implementation

**Main Menu Configuration**:
```c
MenuItem MainMenuItems[] = {
    {.General_item_text = "Motor Settings", .Tiles_Icon = Image_motor},
    {.General_item_text = "Overcurrent Protection", .Tiles_Icon = Image_protection},
    {.General_item_text = "Device Info", .Tiles_Icon = Image_device_info},
    {.General_item_text = NULL}  // Terminator
};
```

**Interactive Windows**:
- **PWM Duty Cycle Window**: Float slider (0-100%) with progress bar
- **Current Limit Window**: Float slider (0.1-5.0A) with visual feedback
- **Brightness Window**: Integer adjustment (5-255) for display control

### Custom Icons

**Motor Monitor Specific Icons (32x32)**:
- `Image_motor[]` - Circular motor with center shaft representation
- `Image_protection[]` - Shield-based protection symbol with electrical elements
- `Image_device_info[]` - Chip outline with information indicators

### UI Integration

**Initialization Sequence**:
1. Initialize OLED hardware driver (I2C-based SSD1309)
2. Setup UI timer integration with SysTick system
3. Configure button input mapping (4-button navigation)
4. Load main menu page and start UI main loop

**Event Handling**:
- **Button Navigation**: Up/Down for selection, Enter for confirm, Back for return
- **Long Press Support**: Accelerated navigation for numeric adjustments
- **Smooth Animations**: PID-curve based transitions between menu items
- **Real-time Updates**: Motor parameters reflected instantly in UI

### UI Performance Features

- **Tile-based Main Menu**: Horizontal scrolling with smooth animations
- **List-based Submenus**: Vertical navigation with cursor highlighting
- **Double-buffered Rendering**: Smooth visual updates without flicker
- **Partial Screen Updates**: Efficient rendering for better performance
- **Font System**: Multiple sizes (8px, 12px, 16px, 20px) with Chinese support

### Integration with Motor Control

**Variable Binding**:
```c
float motor_pwm_duty = 50.0f;      // PWM duty cycle (0-100%)
float motor_current_limit = 2.0f;   // Current limit (A)
bool motor_enabled = false;         // Motor enable state
bool motor_direction = false;       // Motor direction (CW/CCW)
```

**Real-time Monitoring**:
- UI automatically reflects changes in motor control variables
- Interactive sliders provide immediate feedback
- Protection settings are enforced in real-time motor control logic

### Usage Guidelines

**Adding New Menu Items**:
1. Define MenuItem structure with appropriate callbacks
2. Create MenuWindow for interactive controls if needed
3. Add menu page configuration with proper navigation hierarchy
4. Update menu data arrays and ensure proper termination

**Custom Window Creation**:
```c
MenuWindow CustomWindow = {
    .General_Width = 80,
    .General_Height = 28,
    .Text_String = "Parameter Name",
    .Text_FontSize = OLED_UI_FONT_12,
    .General_WindowType = WINDOW_ROUNDRECTANGLE,
    .Prob_Data_Float = &your_variable,
    .Prob_DataStep = 0.1f,
    .Prob_MinData = 0.0f,
    .Prob_MaxData = 100.0f
};
```

**Timer Integration**:
- UI refresh rate: 20ms (50Hz) via SysTick interrupt
- Animation frame timing: Optimized for smooth 50fps performance
- Event polling: Integrated with main application event loop

This UI system provides a professional, industrial-grade interface suitable for motor monitoring and control applications, with full customization capabilities for specific hardware requirements.
