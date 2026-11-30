cmake_minimum_required(VERSION 3.22)

# Host-side unit tests. Configure this directory on its own with the host
# compiler; it must not use the arm-none-eabi toolchain file.
#
#   cmake -S tests/host -B build/host-tests
#   cmake --build build/host-tests
#   ctest --test-dir build/host-tests --output-on-failure
project(motor_monitor_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Tests are assert-based, so NDEBUG must never be defined.
string(REPLACE "-DNDEBUG" "" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
string(REPLACE "-DNDEBUG" "" CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}")
string(REPLACE "-DNDEBUG" "" CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL}")

enable_testing()

set(SOFTWARE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../..)

add_executable(test_app_core
    test_app_core.c
    ${SOFTWARE_DIR}/application/src/app_event_queue.c
    ${SOFTWARE_DIR}/application/src/motor_state.c
)
target_include_directories(test_app_core PRIVATE ${SOFTWARE_DIR}/application/inc)

add_executable(test_fpga_protocol
    test_fpga_protocol.c
    ${SOFTWARE_DIR}/communication/fpga_protocol.c
)
target_include_directories(test_fpga_protocol PRIVATE ${SOFTWARE_DIR}/communication)

# Runs the real encoder driver against a fake TIM_TypeDef, so it needs the
# CMSIS device headers and gpio.c to link.
add_executable(test_encoder
    test_encoder.c
    ${SOFTWARE_DIR}/drivers/devices/src/encoder.c
    ${SOFTWARE_DIR}/drivers/mcu/src/gpio.c
)
target_compile_definitions(test_encoder PRIVATE STM32F407xx)
target_include_directories(test_encoder PRIVATE
    ${SOFTWARE_DIR}/drivers/devices/inc
    ${SOFTWARE_DIR}/drivers/mcu/inc
    ${SOFTWARE_DIR}/drivers/cmsis/Include
    ${SOFTWARE_DIR}/drivers/cmsis/Device/ST/STM32F4xx/Include
)

add_executable(test_pid_controller
    test_pid_controller.c
    ${SOFTWARE_DIR}/application/src/pid_controller.c
)
target_include_directories(test_pid_controller PRIVATE ${SOFTWARE_DIR}/application/inc)
target_link_libraries(test_pid_controller PRIVATE m)

foreach(test_name test_app_core test_fpga_protocol test_encoder test_pid_controller)
    target_compile_options(${test_name} PRIVATE -Wall)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
