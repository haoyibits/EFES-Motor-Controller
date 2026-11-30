cmake_minimum_required(VERSION 3.22)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include("cmake/gcc-arm-none-eabi.cmake")

# Core project settings
project(motor_monitor)
enable_language(C CXX ASM)
message("Build type: " ${CMAKE_BUILD_TYPE})

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# Core MCU flags: CPU type, instruction set and FPU setup (STM32F407, Cortex-M4F)
set(cpu_PARAMS
    -mthumb
    -mcpu=cortex-m4
    -mfpu=fpv4-sp-d16
    -mfloat-abi=hard
)

# Linker script
set(linker_script_SRC
    ${CMAKE_SOURCE_DIR}/stm32f407vgtx_FLASH.ld
)

# Sources are explicit so unrelated examples or generated files cannot enter firmware builds.
set(sources_SRCS
        ${CMAKE_SOURCE_DIR}/platform/src/main.c
        ${CMAKE_SOURCE_DIR}/platform/src/bsp.c
        ${CMAKE_SOURCE_DIR}/platform/src/event.c
        ${CMAKE_SOURCE_DIR}/platform/src/irq.c
        ${CMAKE_SOURCE_DIR}/platform/src/motor.c
        ${CMAKE_SOURCE_DIR}/platform/src/motor_config_store.c
        ${CMAKE_SOURCE_DIR}/platform/src/motor_fpga_link.c
        ${CMAKE_SOURCE_DIR}/platform/src/motor_protection.c
        ${CMAKE_SOURCE_DIR}/startup/startup_stm32f407vgtx.s
        ${CMAKE_SOURCE_DIR}/communication/fpga_protocol.c
        ${CMAKE_SOURCE_DIR}/application/src/app_event_queue.c
        ${CMAKE_SOURCE_DIR}/application/src/motor_config_service.c
        ${CMAKE_SOURCE_DIR}/application/src/motor_state.c
        ${CMAKE_SOURCE_DIR}/application/src/motor_ui_model.c
        ${CMAKE_SOURCE_DIR}/application/src/pid_controller.c
        ${CMAKE_SOURCE_DIR}/application/src/ui_menu.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/adc.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/dma.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/gpio.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/i2c.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/rcc.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/spi.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/systick.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/tim.c
        ${CMAKE_SOURCE_DIR}/drivers/mcu/src/uart.c
        ${CMAKE_SOURCE_DIR}/drivers/devices/src/button.c
        ${CMAKE_SOURCE_DIR}/drivers/devices/src/encoder.c
        ${CMAKE_SOURCE_DIR}/drivers/devices/src/ssd1309.c
        ${CMAKE_SOURCE_DIR}/drivers/devices/src/w25q128.c
        ${CMAKE_SOURCE_DIR}/drivers/segger_rtt/RTT/SEGGER_RTT.c
        ${CMAKE_SOURCE_DIR}/drivers/segger_rtt/RTT/SEGGER_RTT_printf.c
        ${CMAKE_SOURCE_DIR}/drivers/cmsis/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/Driver/Hardware_Driver/OLED_UI_Driver.c
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/Driver/Hardware_Driver/OLED_driver.c
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/Driver/Software_Driver/OLED.c
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/Driver/Software_Driver/OLED_Fonts.c
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/OLED_UI/OLED_UI.c
)

# Include directories (all compilers)
set(include_DIRS
        ${CMAKE_SOURCE_DIR}/platform/inc
        ${CMAKE_SOURCE_DIR}/application/inc
        ${CMAKE_SOURCE_DIR}/communication
        ${CMAKE_SOURCE_DIR}/drivers/mcu/inc
        ${CMAKE_SOURCE_DIR}/drivers/devices/inc
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/Driver/Hardware_Driver
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/Driver/Software_Driver
        ${CMAKE_SOURCE_DIR}/drivers/oled_ui_core/OLED_UI
        ${CMAKE_SOURCE_DIR}/drivers/cmsis/Include
        ${CMAKE_SOURCE_DIR}/drivers/segger_rtt/RTT
        ${CMAKE_SOURCE_DIR}/drivers/segger_rtt/Config
        ${CMAKE_SOURCE_DIR}/drivers/cmsis/Device/ST/STM32F4xx/Include
)

# Symbols definition for all compilers
set(symbols_SYMB
        STM32F407xx
)

# Link directories and names of libraries
set(link_DIRS)
set(link_LIBS)

# Link directories setup - must be before executable is added
link_directories(${CMAKE_PROJECT_NAME} ${link_DIRS})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME} ${sources_SRCS})

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${include_DIRS}
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    ${symbols_SYMB}
    $<$<CONFIG:Debug>:DEBUG>
)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME} ${link_LIBS})

# Compiler options
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
    ${cpu_PARAMS}
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
    $<$<COMPILE_LANGUAGE:ASM>:-x assembler-with-cpp -MMD -MP>
    $<$<CONFIG:Debug>:-Og -g3 -ggdb>
    $<$<CONFIG:Release>:-Og -g0>
)

# Linker options
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
    -T${linker_script_SRC}
    ${cpu_PARAMS}
    -Wl,-Map=${CMAKE_PROJECT_NAME}.map
    -u _printf_float # STDIO float formatting support (remove if not used)
    --specs=nosys.specs
    -Wl,--gc-sections
    -Wl,--no-warn-rwx-segments
    -Wl,--start-group
    -lc
    -lm
    -lstdc++
    -lsupc++
    -Wl,--end-group
    -Wl,-z,max-page-size=8 # Allow good software remapping across address space (with proper GCC section making)
    -Wl,--print-memory-usage
)

# Execute post-build to print size, generate hex and bin
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin
)

# OpenOCD programming helpers. Override OPENOCD_CONFIG at configure time when
# using a probe other than DAPLink/CMSIS-DAP.
find_program(OPENOCD_EXECUTABLE NAMES openocd)
set(OPENOCD_CONFIG
    "${CMAKE_SOURCE_DIR}/openocd/daplink.cfg"
    CACHE FILEPATH "OpenOCD board configuration file"
)

if(OPENOCD_EXECUTABLE)
    add_custom_target(flash
        COMMAND ${OPENOCD_EXECUTABLE}
            -f ${OPENOCD_CONFIG}
            -c "program $<TARGET_FILE:${CMAKE_PROJECT_NAME}> verify reset exit"
        DEPENDS ${CMAKE_PROJECT_NAME}
        USES_TERMINAL
        COMMENT "Programming ${CMAKE_PROJECT_NAME} with OpenOCD"
    )

    add_custom_target(erase
        COMMAND ${OPENOCD_EXECUTABLE}
            -f ${OPENOCD_CONFIG}
            -c "init; reset halt; stm32f4x mass_erase 0; reset run; exit"
        USES_TERMINAL
        COMMENT "Erasing STM32F4 flash with OpenOCD"
    )
else()
    message(STATUS "OpenOCD not found: flash and erase targets are disabled")
endif()

# Host unit tests. They are a separate CMake project (tests/host) built with the
# host compiler, so the cross toolchain used above does not apply to them.
add_custom_target(host-tests
    COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR}/tests/host -B ${CMAKE_SOURCE_DIR}/build/host-tests
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_SOURCE_DIR}/build/host-tests
    COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_SOURCE_DIR}/build/host-tests --output-on-failure
    USES_TERMINAL
    COMMENT "Building and running host unit tests"
)
