# Zynq-7020 UART to PWM (SystemVerilog)

这个目录是独立的 Vivado PL 工程源码。STM32F407 通过 USART2 发送 PWM 参数，
Zynq-7020 的可编程逻辑完成 UART 接收、数据帧解析、CRC 校验和 PWM 输出，不依赖
Zynq 的 ARM PS。FPGA 收到每一帧后都会回发一个 ACK/NACK 响应帧，STM32 可以据此
判断参数是否真的生效。

## 当前接口

- 串口：115200 baud、8 data bits、no parity、1 stop bit（8N1），双向
- 板卡：HelloFPGA Smart Zynq SP2，器件 `XC7Z020-CLG484`
- STM32：`PD5/USART2_TX` -> SP2 `J6/1`（FPGA U22，`uart_rx_i`）
- SP2 `J6/2`（FPGA T22，`uart_tx_o`） -> STM32 `PD6/USART2_RX`
- 两块板必须共地，IO 电平必须为 3.3 V
- SP2 `J6/3`（FPGA W22，`pwm_out`）-> 电机驱动器 PWM 输入（不要直接驱动电机）
- STM32 GND -> SP2 `J6/35` 或 `J6/36`
- 板载 LED1 每收到一帧有效配置翻转一次；LED2 遇到错误帧后保持点亮，下一帧有效配置会清除错误

J6 位于靠 HDMI 的一侧，属于 Bank 33。该 Bank 的 VADJ 出厂默认是 3.3 V，但接线前
仍应使用万用表确认。J6/39、J6/40 是 5 V，禁止连接到 STM32 UART 或 FPGA PL IO。
接杜邦线时以 PCB 丝印的 J6 pin 1 或方形焊盘为准，不要仅凭板子摆放方向判断编号。

## 数据帧

多字节整数全部为小端序。CRC 为 CRC-16/CCITT-FALSE：初值 `0xFFFF`，多项式
`0x1021`，覆盖 `version` 到 `flags`。

| 偏移 | 大小 | 字段 | PWM 设置值 |
|---:|---:|---|---|
| 0 | 2 | 帧头 | `AA 55` |
| 2 | 1 | version | `01` |
| 3 | 1 | command | `01`（SET_PWM） |
| 4 | 1 | payload length | `07` |
| 5 | 1 | sequence | STM32 每帧递增 |
| 6 | 4 | frequency_hz | 100 到 50000 Hz |
| 10 | 2 | duty_permille | 0 到 1000，即 0.0% 到 100.0% |
| 12 | 1 | flags | bit0 = PWM enable |
| 13 | 2 | CRC16 | 低字节在前 |

只有帧格式、CRC 和参数范围全部通过时，新配置才生效。错误帧不会改变当前 PWM。

## 响应帧（FPGA -> STM32）

每收完一帧（不管成功还是失败）就会回发一个 7 字节响应，让 STM32 知道这一帧到底
有没有生效。CRC 算法与请求帧相同，覆盖 `version` 到 `sequence`。

| 偏移 | 大小 | 字段 | 说明 |
|---:|---:|---|---|
| 0 | 2 | 帧头 | `AA 55` |
| 2 | 1 | version | `01` |
| 3 | 1 | status | `00`=成功，`01`=CRC 错误，`02`=频率/占空比超范围，`03`=帧格式错误 |
| 4 | 1 | sequence | 回显请求帧的 sequence；帧格式错误时序号还没读到，回 `FF` |
| 5 | 2 | CRC16 | 低字节在前 |

只有 UART 物理层出错（起始/停止位错位）不会有响应——因为此时不知道这个坏字节
属于哪一帧，甚至可能不属于任何一帧；这种情况只反映在 LED2 上。

## 创建 Vivado 工程

默认器件已设为 Smart Zynq SP2 的 `xc7z020clg484-1`：

```bash
cd Zynq7020
vivado -mode batch -source create_project.tcl
# 如果芯片丝印明确是 -2 speed grade：
# vivado -mode batch -source create_project.tcl -tclargs xc7z020clg484-2
```

`constraints/pins.xdc` 已按 SP2 官方 V1.3B 原理图绑定 M19 时钟、KEY1、J6 接口
和板载 LED。SP2 的 PL 有源晶振为 50 MHz，与顶层默认 `CLK_FREQ_HZ=50_000_000`
一致，无需修改。

在 Vivado 中运行仿真时，顶层测试为 `tb_zynq_uart_pwm`。它会发送一帧有效数据，
检查 20 kHz/37.5% 配置和对应的 ACK 响应帧，再发送 CRC 错误帧并确认配置不会被
覆盖、且收到的是 NACK（status=CRC 错误）响应。

## 固化启动（脱离电脑独立运行）

默认只能通过 JTAG（接电脑）加载 bitstream，断电就丢。要让板子只接电源就能跑，
哪怕这个工程完全不用 PS/ARM，Zynq 的启动流程也必须先经过 PS 才能把 bitstream
加载进 PL，所以 `zynq_uart_pwm_top.sv` 顶层多了一组 `DDR_*`/`FIXED_IO_*` 端口
和一个 `INCLUDE_PS` 参数（默认 1，仿真时 testbench 传 0，跳过 PS7 的仿真模型，
因为那是 Xilinx 加密 IP，普通 xvlog 编译不了）。

实际走的是 **SD 卡启动**，不是 QSPI flash 固化——Vivado 2023.2 对 7 系列 Zynq 的
QSPI-over-JTAG 编程有已知问题，烧不进去；SD 卡启动完全不需要 JTAG 参与，把
`BOOT.bin` 复制到 FAT32 卡里插上就行。`create_ps_bd.tcl` 建好的 PS block design
里 QSPI 配置也留着（万一以后要用），但当前固化用的是 SD0（MIO 40..45）。

完整操作步骤（Vivado 建工程/PS block design、综合出 bitstream、Vitis 建
platform/编译 FSBL/打包 BOOT.bin、SD 卡设置、启动模式拨码开关，以及过程中踩过
的坑）见 [`BOOT_SETUP.md`](BOOT_SETUP.md)。

## RTL 结构

- `rtl/crc16_pkg.sv`：CRC-16/CCITT-FALSE 函数，请求帧解析和响应帧发送共用
- `rtl/uart_rx.sv`：带输入双触发同步和停止位检查的 UART RX
- `rtl/uart_tx.sv`：UART TX，逐位移位发送
- `rtl/pwm_packet_parser.sv`：帧同步、CRC16、范围校验、原子配置更新，并给出
  ACK/NACK 所需的 status/sequence
- `rtl/response_frame_tx.sv`：拼装 7 字节 ACK/NACK 响应帧并通过 `uart_tx` 发出
- `rtl/serial_divider.sv`：逐位移位相减的串行除法器，供 `pwm_nco` 使用（避免
  组合除法器在 50 MHz 下时序收不了）
- `rtl/pwm_nco.sv`：32 位相位累加器 PWM
- `rtl/zynq_uart_pwm_top.sv`：工程顶层
- `sim/tb_zynq_uart_pwm.sv`：SystemVerilog 自检 testbench

PWM 采用 NCO，相位步进值按频率计算，因此实际频率存在极小的量化误差；在 50 MHz
时钟和本项目 100 Hz 到 50 kHz 范围内足以用于电机 PWM 控制。
