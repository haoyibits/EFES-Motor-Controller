# Step 2 of 2 (run after create_project.tcl -- see that file's header and
# BOOT_SETUP.md for the full flow). Adds a Zynq7 Processing System block
# design so the bitstream can be booted standalone (the PL-only design
# itself does not use the PS for anything).
#   vivado -mode batch -source create_project.tcl
#   vivado -mode batch -source create_ps_bd.tcl

set script_dir [file dirname [file normalize [info script]]]
set project_dir [file join $script_dir build]

if {[current_project -quiet] eq ""} {
    open_project [file join $project_dir motor_monitor_zynq.xpr]
}

create_bd_design "zynq_ps"

set ps7 [create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7:5.5 processing_system7_0]

apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
    -config {make_external "FIXED_IO, DDR"} \
    [get_bd_cells processing_system7_0]

# This design does not use the PS for anything (pure PL logic), so disable
# the AXI ports the automation step above enables by default.
#
# DDR must stay enabled even though nothing here ever touches it: Xilinx's
# standard FSBL (main.c) wraps its *entire* "load and hand off the boot
# image" logic -- boot-mode detection, flash/SD init, LoadBootImage(), the
# works -- inside `#if defined(XPAR_PS7_DDR_0_S_AXI_BASEADDR) || ...`; the
# #else is just `OutputStatus(NO_DDR); FsblFallback();`. Disabling DDR was
# an earlier attempt at fixing a JTAG QSPI flash-programming failure, but it
# silently broke booting altogether (QSPI or SD) since the FSBL never even
# tries to load the bitstream without DDR present. The QSPI part number here
# (MT41K256M16RE-125, 16-bit) is confirmed correct against hellofpga's own
# Smart Zynq SP2 tutorial screenshots, not guessed.
#
# QSPI is kept enabled (with feedback clock, matching the board vendor's own
# reference config) even though flashing it via Vivado 2023.2's JTAG
# program_hw_cfgmem consistently fails here ("Problem in running uboot" /
# "Flash programming initialization failed") -- a documented Vivado 2021.x+
# issue with 7-series Zynq QSPI-over-JTAG programming, not something this
# project controls. SD0 (microSD/TF slot, MIO 40..45, matching the board
# vendor's default) is enabled as the actual boot path: BOOT.bin just gets
# copied onto a FAT32 card, sidestepping JTAG flash programming entirely.
#
# Just enabling DDR with the right part number was NOT enough on real
# hardware: the FSBL's own DDRInitCheck() (a live read/write sanity test)
# failed with DDR_INIT_FAIL, confirmed by halting the ARM core over JTAG
# after boot and reading r0 == 0xA007 while parked in FsblHookFallback's
# safe-halt loop. Zynq-7000's DDR3 controller relies on static per-lane
# board-delay/trace-length calibration data, not just the part number, and
# this board isn't in Xilinx's board-file database so the wizard's generic
# defaults for that data don't match its actual PCB layout. The values below
# are copied verbatim from hellofpga's own working reference project for
# this exact board (07_PS_TF_BOOT_TEST, downloaded from their QSPI/SD boot
# tutorials) -- real measured per-pin package lengths, not guesses.
set_property -dict [list \
    CONFIG.PCW_USE_M_AXI_GP0 {0} \
    CONFIG.PCW_UIPARAM_DDR_ENABLE {1} \
    CONFIG.PCW_UIPARAM_DDR_PARTNO {MT41K256M16 RE-125} \
    CONFIG.PCW_UIPARAM_DDR_MEMORY_TYPE {DDR 3} \
    CONFIG.PCW_UIPARAM_DDR_BUS_WIDTH {16 Bit} \
    CONFIG.PCW_UIPARAM_DDR_ECC {Disabled} \
    CONFIG.PCW_UIPARAM_DDR_AL {0} \
    CONFIG.PCW_UIPARAM_DDR_BL {8} \
    CONFIG.PCW_UIPARAM_DDR_ADV_ENABLE {0} \
    CONFIG.PCW_UIPARAM_DDR_HIGH_TEMP {Normal (0-85)} \
    CONFIG.PCW_UIPARAM_DDR_FREQ_MHZ {533.333333} \
    CONFIG.PCW_UIPARAM_DDR_USE_INTERNAL_VREF {0} \
    CONFIG.PCW_UIPARAM_DDR_TRAIN_DATA_EYE {1} \
    CONFIG.PCW_UIPARAM_DDR_TRAIN_READ_GATE {1} \
    CONFIG.PCW_UIPARAM_DDR_TRAIN_WRITE_LEVEL {1} \
    CONFIG.PCW_UIPARAM_DDR_BOARD_DELAY0 {0.25} \
    CONFIG.PCW_UIPARAM_DDR_BOARD_DELAY1 {0.25} \
    CONFIG.PCW_UIPARAM_DDR_BOARD_DELAY2 {0.25} \
    CONFIG.PCW_UIPARAM_DDR_BOARD_DELAY3 {0.25} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_STOP_EN {0} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_0_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_0_PACKAGE_LENGTH {80.4535} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_0_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_1_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_1_PACKAGE_LENGTH {80.4535} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_1_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_2_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_2_PACKAGE_LENGTH {80.4535} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_2_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_3_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_3_PACKAGE_LENGTH {80.4535} \
    CONFIG.PCW_UIPARAM_DDR_CLOCK_3_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQS_TO_CLK_DELAY_0 {0.0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_TO_CLK_DELAY_1 {0.0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_TO_CLK_DELAY_2 {0.0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_TO_CLK_DELAY_3 {0.0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_0_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_0_PACKAGE_LENGTH {105.056} \
    CONFIG.PCW_UIPARAM_DDR_DQS_0_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQS_1_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_1_PACKAGE_LENGTH {66.904} \
    CONFIG.PCW_UIPARAM_DDR_DQS_1_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQS_2_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_2_PACKAGE_LENGTH {89.1715} \
    CONFIG.PCW_UIPARAM_DDR_DQS_2_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQS_3_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQS_3_PACKAGE_LENGTH {113.63} \
    CONFIG.PCW_UIPARAM_DDR_DQS_3_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQ_0_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQ_0_PACKAGE_LENGTH {98.503} \
    CONFIG.PCW_UIPARAM_DDR_DQ_0_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQ_1_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQ_1_PACKAGE_LENGTH {68.5855} \
    CONFIG.PCW_UIPARAM_DDR_DQ_1_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQ_2_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQ_2_PACKAGE_LENGTH {90.295} \
    CONFIG.PCW_UIPARAM_DDR_DQ_2_PROPOGATION_DELAY {160} \
    CONFIG.PCW_UIPARAM_DDR_DQ_3_LENGTH_MM {0} \
    CONFIG.PCW_UIPARAM_DDR_DQ_3_PACKAGE_LENGTH {103.977} \
    CONFIG.PCW_UIPARAM_DDR_DQ_3_PROPOGATION_DELAY {160} \
    CONFIG.PCW_QSPI_PERIPHERAL_ENABLE {1} \
    CONFIG.PCW_QSPI_GRP_SINGLE_SS_ENABLE {1} \
    CONFIG.PCW_QSPI_GRP_FBCLK_ENABLE {1} \
    CONFIG.PCW_SD0_PERIPHERAL_ENABLE {1} \
    CONFIG.PCW_SD0_SD0_IO {MIO 40 .. 45} \
] $ps7

validate_bd_design
save_bd_design [current_bd_design]

make_wrapper -files [get_files [file join $project_dir motor_monitor_zynq.srcs sources_1 bd zynq_ps zynq_ps.bd]] -top
add_files -norecurse [file join $project_dir motor_monitor_zynq.gen sources_1 bd zynq_ps hdl zynq_ps_wrapper.v]

update_compile_order -fileset sources_1

puts "PS block design created: zynq_ps (QSPI + SD0 + DDR3 MT41K256M16RE-125 enabled)"
puts "Next: instantiate zynq_ps_wrapper inside zynq_uart_pwm_top.sv"
