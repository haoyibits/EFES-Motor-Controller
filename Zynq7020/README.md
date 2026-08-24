# Zynq-7020 UART to PWM (SystemVerilog)

这个目录是独立的 Vivado PL 工程源码。STM32F407 通过 USART2 发送 PWM 参数，
Zynq-7020 的可编程逻辑完成 UART 接收、数据帧解析、CRC 校验和 PWM 输出，不依赖
Zynq 的 ARM PS。

## 当前接口

- 串口：115200 baud、8 data bits、no parity、1 stop bit（8N1）
- 板卡：HelloFPGA Smart Zynq SP2，器件 `XC7Z020-CLG484`
- STM32：`PD5/USART2_TX` -> SP2 `J6/1`（FPGA U22，`uart_rx_i`）
- 两块板必须共地，IO 电平必须为 3.3 V
- SP2 `J6/3`（FPGA W22，`pwm_out`）-> 电机驱动器 PWM 输入（不要直接驱动电机）
- STM32 GND -> SP2 `J6/35` 或 `J6/36`
- STM32 `PD6/USART2_RX` 暂时预留，当前版本是 STM32 到 FPGA 的单向参数链路
- `J6/2`（FPGA T22）预留给以后增加 FPGA UART TX/ACK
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
检查 20 kHz/37.5% 配置，再发送 CRC 错误帧并确认配置不会被覆盖。

## RTL 结构

- `rtl/uart_rx.sv`：带输入双触发同步和停止位检查的 UART RX
- `rtl/pwm_packet_parser.sv`：帧同步、CRC16、范围校验与原子配置更新
- `rtl/pwm_nco.sv`：32 位相位累加器 PWM，避免运行时可变整数除法器
- `rtl/zynq_uart_pwm_top.sv`：工程顶层
- `sim/tb_zynq_uart_pwm.sv`：SystemVerilog 自检 testbench

PWM 采用 NCO，相位步进值按频率计算，因此实际频率存在极小的量化误差；在 50 MHz
时钟和本项目 100 Hz 到 50 kHz 范围内足以用于电机 PWM 控制。
