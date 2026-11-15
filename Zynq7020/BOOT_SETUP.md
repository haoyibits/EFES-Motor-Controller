# From a Fresh Checkout to SD-Card Standalone Boot

Full walkthrough for going from a clean Vivado project to the board booting
this design standalone (power only, no computer attached) off an SD card,
plus the gotchas hit along the way. Board is a HelloFPGA Smart Zynq SP2
(`XC7Z020CLG484-1`); Vivado / Vitis are both 2023.2.

## TL;DR

- **Standalone boot goes through the SD card, not QSPI flash.** See
  "Gotchas" #2 below for why.
- DDR must be enabled, and it needs the board vendor's actual board-level
  calibration data, not just the right part number. See "Gotchas" #3.
- All of this is already baked into `create_ps_bd.tcl` -- just run it, no
  need to re-derive any of this by hand in the GUI.

## What the two Tcl scripts do

- **`create_project.tcl`** -- creates the Vivado project itself: new
  project, adds the `rtl/*.sv` / `constraints/pins.xdc` /
  `sim/tb_zynq_uart_pwm.sv` sources, sets the top modules and the target
  part (`xc7z020clg484-1` by default).
- **`create_ps_bd.tcl`** -- adds the Zynq7 Processing System block design on
  top of that project: DDR3 (with the board-specific calibration data),
  QSPI (with feedback clock), and SD0, then generates `zynq_ps_wrapper` and
  adds it to the project sources. This is what makes standalone boot
  possible at all -- without it the bitstream only loads over JTAG.

Run them in order:

```bash
cd Zynq7020
vivado -mode batch -source create_project.tcl
vivado -mode batch -source create_ps_bd.tcl
```

## 1. Vivado: create the project + PS block design

Same two commands as above. `create_ps_bd.tcl`'s Zynq7 Processing System
configuration includes:

- **DDR3**: `MT41K256M16RE-125`, 16-bit, plus a full set of
  `PCW_UIPARAM_DDR_*` board-delay/trace-length parameters (each data line
  has a different package length -- these are copied verbatim from the
  board vendor's own reference project, not Vivado wizard defaults; the
  wizard defaults fail the FSBL's DDR self-test on this board).
- **QSPI**: enabled, single flash, with feedback clock (MIO 8). The flash
  chip on this board is a `W25Q128JV`; Vivado's part library only lists
  `w25q128fv-qspi-x4-single` (JV is a compatible successor to FV and shares
  the same part definition/alias in the library).
- **SD0**: enabled, `MIO 40..45` (the microSD/TF slot) -- this is what
  standalone boot actually uses.
- `PCW_USE_M_AXI_GP0 {0}`: disables the auto-generated AXI master port;
  this design's PS side does no data exchange with the PL at all.
- Generates `zynq_ps_wrapper` and adds it to the project sources.

After this, `zynq_uart_pwm_top.sv`'s top level instantiates that wrapper
(already wired up; the `INCLUDE_PS` parameter controls whether it's
instantiated at all -- testbenches pass 0, since the PS7 simulation model is
encrypted IP that plain xvlog can't compile).

## 2. Synthesis / implementation / bitstream / hardware export

```tcl
# Continuing in the same Vivado session as above, or a fresh
# `vivado -mode batch` run with these commands appended:
update_compile_order -fileset sources_1
launch_runs synth_1 -jobs 8
wait_on_run synth_1
launch_runs impl_1 -jobs 8 -to_step write_bitstream
wait_on_run impl_1
open_run impl_1
report_timing_summary -delay_type max -max_paths 5 -file build/timing.rpt
write_hw_platform -fixed -include_bit -force build/motor_monitor_zynq_wrapper.xsa
```

Timing should close (positive WNS). `build/motor_monitor_zynq_wrapper.xsa`
is the hardware description Vitis needs -- it already has the bitstream
embedded.

## 3. Vitis: create the platform, build the FSBL, package BOOT.bin

Vitis 2023.2 is the new unified IDE (not the old Xilinx SDK), so the flow
differs a bit from older tutorials:

1. **File → New → Platform Project**, "Create from hardware (XSA)", point
   it at the `.xsa` from step 2 (**double-check the path and timestamp are
   current** -- picking a stale `.xsa` after changing the PS7 config but
   before re-exporting hardware was one of the mistakes made along the way).
2. Build the Platform Project. **The unified IDE automatically brings along
   a `zynq_fsbl` component and builds it** -- unlike the old SDK flow, there
   is no need to manually create a separate Application Project and pick
   the "Zynq FSBL" template. Doing that manually and picking the wrong
   template (e.g. Empty Application) produces
   `[ERROR] fsbl build failed. No sources present for the build.` -- if
   that happens, just use the platform's own `zynq_fsbl` instead of
   creating a new one.
   - The FSBL output lands at
     `vitis_ws/<platform-name>/zynq_fsbl/build/fsbl.elf`.
3. **Xilinx → Create Boot Image → Zynq**:
   - Add two partitions in order: `fsbl.elf` first (auto-detected as
     `[bootloader]`), then
     `build/motor_monitor_zynq.runs/impl_1/zynq_uart_pwm_top.bit`.
   - No third (application) partition is needed -- the PS side never runs
     any user code in this design; the FSBL's job ends once it configures
     the PL.
   - Leave Use Encryption / Use Authentication unchecked.
   - Set an Output Image path and generate `BOOT.bin`.

## 4. Write it to the SD card, set the boot mode

1. Get a **FAT32-formatted, single-partition** microSD/TF card (per the
   vendor's own notes: larger/faster cards can be less compatible -- try a
   different card if boot doesn't work).
2. Copy `BOOT.bin` to the card's **root directory**, filename exactly
   `BOOT.bin`.
3. Insert the card, set the board's boot-mode DIP switch to **SD** (usually
   silkscreened as a "BOOT S1 S2" table with JTAG / QSPI / SD rows).
4. **Power-cycle the board, or press POR RST** -- just inserting the card
   without a reset does nothing, since the boot-mode pins are only latched
   at reset/power-on.
5. Watch the board's LEDs: the DONE LED lighting up means the bitstream
   configured the PL successfully; this design's LED1 toggles on receiving
   a valid frame from the STM32, which is a good way to confirm the PL
   logic is actually running.

## Gotchas hit along the way (kept for future reference)

1. **Vitis unified IDE: "No sources present for the build".** A separate
   Application component was created by hand alongside the platform's own
   `zynq_fsbl`, with the template accidentally left as Empty Application, so
   its `src/` was genuinely empty. The FSBL was already built automatically
   as part of the platform -- no need to create a second one.

2. **JTAG QSPI flash programming fails** with `Problem in running uboot` /
   `Flash programming initialization failed`. What was ruled out first:
   boot-mode jumper was confirmed JTAG, Vitis's JTAG connection was closed
   before retrying, JTAG clock was lowered -- none of it helped. Then:
   - Vivado's own install directory has `data/xicom/cfgmem/uboot/` --
     Vivado programs Zynq QSPI flash using its own bundled u-boot image
     (`zynq_qspi_x4_single.bin` for this flash type), not the project's
     FSBL. The FSBL only brings the PS up; the actual flash read/write is
     done by that bundled u-boot.
   - Trenz Electronic's documentation explicitly states **Vivado 2021.x and
     later have a known problem with QSPI-over-JTAG programming for 7-series
     Zynq**, and the recommended workaround is either an older Vivado
     version or a different boot method.
   - Decision: sidestep it entirely and boot from SD instead (SD0 added in
     `create_ps_bd.tcl`), which needs no JTAG flash programming at all. The
     QSPI configuration (feedback clock included) is still kept in the PS7
     config in case QSPI boot is worth revisiting later with a working
     toolchain -- the hardware side is already configured correctly for it.

3. **DDR: the right part number alone isn't enough -- board-level
   calibration data is required.**
   - DDR was disabled entirely at one point, on the theory that DDR
     calibration was hanging the FSBL. That broke booting altogether (both
     SD and QSPI) -- reading Xilinx's stock FSBL source (`main.c`) showed
     the *entire* "load and hand off the boot image" logic is wrapped in
     `#if defined(XPAR_PS7_DDR_0_S_AXI_BASEADDR)`; without DDR, the FSBL
     just prints `NO_DDR` and halts, regardless of boot device.
   - With DDR re-enabled and the right part number (`MT41K256M16RE-125`,
     matching the vendor's own tutorial screenshots), SD boot still didn't
     work -- the DONE LED never lit.
   - **Diagnosis**: with the board still powered on and "stuck" on the
     current firmware (no reprogramming), attach directly over JTAG with
     `xsct` and read the live state:
     ```
     connect
     targets
     targets -set -nocase -filter {name =~ "*Cortex-A9*0"}
     stop
     rrd
     ```
     The PC was parked inside `FsblHookFallback` (located by matching the
     address against `fsbl.elf`'s symbol table), confirming the FSBL did
     run and hit a fatal error before parking itself in its safe-halt loop.
     Register `r0` held `0xA007`, which matches `DDR_INIT_FAIL` in
     `fsbl.h` -- the FSBL's own DDR read/write self-test had failed.
   - Root cause: Zynq-7000's DDR3 timing depends on static calibration data
     matched to the actual PCB trace lengths, not just the part number --
     and this board isn't in Xilinx's board-file database, so the wizard's
     generic defaults for that data don't match its real layout.
   - Fix: found a "full project download" link on the hellofpga tutorial
     page (`07_PS_TF_BOOT_TEST.zip`), downloaded and extracted it, and read
     the `PCW_UIPARAM_DDR_*` values out of its `.bd` file (JSON format) --
     `BOARD_DELAY0-3`, per-line `PACKAGE_LENGTH`/`PROPOGATION_DELAY` for
     each `CLOCK_x`/`DQS_x`/`DQ_x`, etc. Those are the vendor's actual
     measured values, copied verbatim into `create_ps_bd.tcl`. The DDR
     self-test passed and SD boot worked after that.

4. **Intermittent file-read errors in this environment.** Running
   `create_bd_design` / `apply_bd_automation` in Vivado batch mode on this
   machine occasionally fails claiming some rule file "can't be read" (a
   different file each time -- `busdef.tcl`, `sc_cosim_util.tcl`,
   `roe_framer`-related files, etc.), even though the files genuinely exist
   on disk. Simply re-running the same script unchanged usually succeeds.
   Suspected antivirus real-time-scan interference rather than an actual
   script or install defect.
