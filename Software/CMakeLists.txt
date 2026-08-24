cmake_minimum_required(VERSION 3.22)

#
# User is free to modify the file as much as necessary
#

#list(APPEND CMAKE_MODULE_PATH "C:/Users/user1/Downloads/CmakeTestProject/cmake")
list(APPEND CMAKE_MODULE_PATH "{{sr:cmake_path}}")
message("Build CMAKE_MODULE_PATH: " ${CMAKE_MODULE_PATH})
include("cmake/gcc-arm-none-eabi.cmake")
message("Build CMAKE_MODULE_PATH: " ${CMAKE_MODULE_PATH})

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

# Core MCU flags, CPU type, instruction set and FPU setup
set(cpu_PARAMS 
    # Other parameters
    # -mthumb
    # -mcpu, -mfloat, -mfloat-abi, ...
)

# Sources are explicit so unrelated examples or generated files cannot enter firmware builds.
set(sources_SRCS
        ${CMAKE_SOURCE_DIR}/Communication/Src/fpga_protocol.c
        ${CMAKE_SOURCE_DIR}/Application/Src/app_event_queue.c
        ${CMAKE_SOURCE_DIR}/Application/Src/motor_config_service.c
        ${CMAKE_SOURCE_DIR}/Application/Src/motor_state.c
        ${CMAKE_SOURCE_DIR}/Application/Src/motor_ui_model.c
        ${CMAKE_SOURCE_DIR}/Src/bsp.c
        ${CMAKE_SOURCE_DIR}/Src/event.c
        ${CMAKE_SOURCE_DIR}/Src/irq.c
        ${CMAKE_SOURCE_DIR}/Src/motor.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/adc.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/button.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/dma.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/encoder.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/gpio.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/i2c.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/rcc.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/spi.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/ssd1309.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/systick.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/tim.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/uart.c
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Src/w25q128.c
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/RTT/RTT/SEGGER_RTT.c
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/RTT/RTT/SEGGER_RTT_printf.c
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/Driver/Hardware_Driver/OLED_UI_Driver.c
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/Driver/Hardware_Driver/OLED_driver.c
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/Driver/Software_Driver/OLED.c
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/Driver/Software_Driver/OLED_Fonts.c
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/OLED_UI/OLED_UI.c
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/OLED_UI/OLED_UI_MenuData.c
)
# Include directories for all compilers
set(include_DIRS
        ${CMAKE_SOURCE_DIR}/Communication/Inc
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Include
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/RTT/RTT
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/RTT/Config
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
        ${CMAKE_SOURCE_DIR}/Application/Inc
        ${CMAKE_SOURCE_DIR}/Inc
        ${CMAKE_SOURCE_DIR}/Drivers/Register_base/Inc
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/Driver/Hardware_Driver
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/Driver/Software_Driver
        ${CMAKE_SOURCE_DIR}/Drivers/OLED_UI_Core/OLED_UI
        
) 

# Include directories for each compiler
set(include_c_DIRS)
set(include_cxx_DIRS)
set(include_asm_DIRS)

# Symbols definition for all compilers
set(symbols_SYMB
        STM32F407xx
)

# Symbols definition for each compiler
set(symbols_c_SYMB)
set(symbols_cxx_SYMB)
set(symbols_asm_SYMB)

# Link directories and names of libraries
set(link_DIRS)
set(link_LIBS)

# Linker script
set(linker_script_SRC)

# Compiler options
set(compiler_OPTS)

# Linker options
set(linker_OPTS)

# Now call generated cmake
# This will add script generated
# information to the project
include("cmake/vscode_generated.cmake")

# Link directories setup
# Must be before executable is added
link_directories(${CMAKE_PROJECT_NAME} ${link_DIRS})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME} ${sources_SRCS})

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${include_DIRS}
    $<$<COMPILE_LANGUAGE:C>: ${include_c_DIRS}>
    $<$<COMPILE_LANGUAGE:CXX>: ${include_cxx_DIRS}>
    $<$<COMPILE_LANGUAGE:ASM>: ${include_asm_DIRS}>
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    ${symbols_SYMB}
    $<$<COMPILE_LANGUAGE:C>: ${symbols_c_SYMB}>
    $<$<COMPILE_LANGUAGE:CXX>: ${symbols_cxx_SYMB}>
    $<$<COMPILE_LANGUAGE:ASM>: ${symbols_asm_SYMB}>

    # Configuration specific
    $<$<CONFIG:Debug>:DEBUG>
    $<$<CONFIG:Release>: >
)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME} ${link_LIBS})

# Compiler options
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
    ${cpu_PARAMS}
    ${compiler_OPTS}
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
    $<$<COMPILE_LANGUAGE:C>: >
    $<$<COMPILE_LANGUAGE:CXX>:

    # -Wno-volatile
    # -Wold-style-cast
    # -Wuseless-cast
    # -Wsuggest-override
    >
    $<$<COMPILE_LANGUAGE:ASM>:-x assembler-with-cpp -MMD -MP>
    $<$<CONFIG:Debug>:-Og -g3 -ggdb>
    $<$<CONFIG:Release>:-Og -g0>
)

# Linker options
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
    -T${linker_script_SRC}
    ${cpu_PARAMS}
    ${linker_OPTS}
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
