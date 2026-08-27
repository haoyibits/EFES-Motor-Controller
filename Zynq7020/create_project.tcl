# Creates the Vivado project itself: new project, RTL/constraints/testbench
# sources added, top modules and part set. This is step 1 of 2 -- see
# create_ps_bd.tcl for step 2 (the PS7 block design needed for standalone
# boot) and BOOT_SETUP.md for the full flow.
#
# Run from a Vivado Tcl console or shell:
#   vivado -mode batch -source create_project.tcl
# Optional part override:
#   vivado -mode batch -source create_project.tcl -tclargs xc7z020clg484-2

set script_dir [file dirname [file normalize [info script]]]
set part_name [expr {$argc > 0 ? [lindex $argv 0] : "xc7z020clg484-1"}]
set project_dir [file join $script_dir build]

create_project motor_monitor_zynq $project_dir -part $part_name -force
set_property target_language Verilog [current_project]
set_property simulator_language Mixed [current_project]

add_files [glob [file join $script_dir rtl *.sv]]
add_files -fileset constrs_1 [file join $script_dir constraints pins.xdc]
add_files -fileset sim_1 [file join $script_dir sim tb_zynq_uart_pwm.sv]

set_property top zynq_uart_pwm_top [current_fileset]
set_property top tb_zynq_uart_pwm [get_filesets sim_1]
update_compile_order -fileset sources_1
update_compile_order -fileset sim_1

puts "Created project for $part_name at $project_dir"
puts "Smart Zynq SP2 pins and its 50 MHz PL clock are already constrained."

# Standalone boot (SD card or QSPI flash, as opposed to JTAG programming)
# needs a PS7 block design to boot the PS first, which then loads this
# bitstream into the PL. That is not required to build/simulate/program-
# over-JTAG this project, so it is not run automatically here. Run
# create_ps_bd.tcl next if/when you actually need standalone boot -- see
# BOOT_SETUP.md for the full flow (Vivado through Vitis through the SD card).
