## HelloFPGA Smart Zynq SP2 (XC7Z020-CLG484), hardware V1.0-V1.3B
## Source: SmartZynq_SP2_Schematic_V1d3B_20260413.pdf, pages 10-12.
##
## External wiring uses J6 (BANK33 VADJ, next to HDMI):
##   J6/1  (U22) <- STM32 PD5 / USART2_TX
##   J6/2  (T22) -> STM32 PD6 / USART2_RX (ACK/NACK response)
##   J6/3  (W22) -> motor-driver PWM input
##   J6/35 or J6/36 -> STM32 GND
##
## BANK33 VADJ is 3.3 V by default. Verify it is actually 3.3 V before wiring
## the STM32. Never connect either board's 5 V rail to a PL I/O.

set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]

## On-board 50 MHz PL oscillator
set_property -dict {PACKAGE_PIN M19 IOSTANDARD LVCMOS33} [get_ports clk]
create_clock -name pl_clk_50m -period 20.000 [get_ports clk]

## On-board KEY1, active low: press to reset the UART/PWM logic
set_property -dict {PACKAGE_PIN K21 IOSTANDARD LVCMOS33 PULLUP true} [get_ports rst_n]

## J6/1, BANK33: UART receive from STM32
set_property -dict {PACKAGE_PIN U22 IOSTANDARD LVCMOS33 PULLUP true} [get_ports uart_rx_i]

## J6/3, BANK33: PWM output
set_property -dict {PACKAGE_PIN W22 IOSTANDARD LVCMOS33 DRIVE 8 SLEW SLOW} [get_ports pwm_out]

## On-board LEDs. Activity toggles after each accepted frame; error stays on
## after a bad frame and clears when the next valid frame is accepted.
set_property -dict {PACKAGE_PIN P20 IOSTANDARD LVCMOS33 DRIVE 8} [get_ports link_activity]
set_property -dict {PACKAGE_PIN P21 IOSTANDARD LVCMOS33 DRIVE 8} [get_ports link_error]

## J6/2, BANK33: ACK/NACK response back to STM32 (PD6/USART2_RX)
set_property -dict {PACKAGE_PIN T22 IOSTANDARD LVCMOS33 DRIVE 8 SLEW SLOW} [get_ports uart_tx_o]
