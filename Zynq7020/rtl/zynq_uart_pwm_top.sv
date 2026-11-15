`timescale 1ns / 1ps

module zynq_uart_pwm_top #(
    parameter integer CLK_FREQ_HZ = 50_000_000,
    parameter integer BAUD_RATE   = 115_200,
    // The PS7 simulation model is Xilinx encrypted IP that needs the Vivado
    // simulation libraries compiled for the target simulator; plain xvlog
    // can't elaborate it. Synthesis always wants the PS (it has to boot
    // first to load this bitstream from QSPI flash), so default this to 1
    // and have testbenches instantiate with INCLUDE_PS(0) instead.
    parameter bit INCLUDE_PS = 1'b1
) (
    input  logic clk,
    input  logic rst_n,
    input  logic uart_rx_i,
    output logic pwm_out,
    output logic uart_tx_o,
    output logic link_activity,
    output logic link_error,

    // Zynq PS pins. This design never touches the PS itself (pure PL logic),
    // but the PS still has to boot first to load this bitstream into the PL,
    // so its dedicated pins have to be present on the top level. No XDC
    // constraints needed for these -- Vivado places them on the fixed PS
    // package pins automatically.
    //
    // DDR is wired up even though nothing here ever uses it: Xilinx's
    // standard FSBL only loads/hands off a boot image at all when DDR is
    // present in the PS7 config (see create_ps_bd.tcl for the full
    // explanation) -- without it the FSBL just prints NO_DDR and gives up,
    // for any boot device (QSPI or SD).
    inout wire [14:0] DDR_addr,
    inout wire [2:0]  DDR_ba,
    inout wire        DDR_cas_n,
    inout wire        DDR_ck_n,
    inout wire        DDR_ck_p,
    inout wire        DDR_cke,
    inout wire        DDR_cs_n,
    inout wire [3:0]  DDR_dm,
    inout wire [31:0] DDR_dq,
    inout wire [3:0]  DDR_dqs_n,
    inout wire [3:0]  DDR_dqs_p,
    inout wire        DDR_odt,
    inout wire        DDR_ras_n,
    inout wire        DDR_reset_n,
    inout wire        DDR_we_n,
    inout wire        FIXED_IO_ddr_vrn,
    inout wire        FIXED_IO_ddr_vrp,
    inout wire [53:0] FIXED_IO_mio,
    inout wire        FIXED_IO_ps_clk,
    inout wire        FIXED_IO_ps_porb,
    inout wire        FIXED_IO_ps_srstb
);
    logic [7:0] rx_data;
    logic rx_valid;
    logic uart_framing_error;
    logic [31:0] frequency_hz;
    logic [15:0] duty_permille;
    logic pwm_enable;
    logic [7:0] last_sequence;
    logic config_valid;
    logic parser_error;
    logic [7:0] status_code;
    logic [7:0] response_sequence;
    logic response_send;

    uart_rx #(
        .CLK_FREQ_HZ(CLK_FREQ_HZ),
        .BAUD_RATE(BAUD_RATE)
    ) uart_rx_inst (
        .clk(clk),
        .rst_n(rst_n),
        .rx(uart_rx_i),
        .data(rx_data),
        .data_valid(rx_valid),
        .framing_error(uart_framing_error)
    );

    pwm_packet_parser parser_inst (
        .clk(clk),
        .rst_n(rst_n),
        .rx_data(rx_data),
        .rx_valid(rx_valid),
        .frequency_hz(frequency_hz),
        .duty_permille(duty_permille),
        .pwm_enable(pwm_enable),
        .last_sequence(last_sequence),
        .config_valid(config_valid),
        .frame_error(parser_error),
        .status_code(status_code),
        .response_sequence(response_sequence)
    );

    assign response_send = config_valid || parser_error;

    response_frame_tx #(
        .CLK_FREQ_HZ(CLK_FREQ_HZ),
        .BAUD_RATE(BAUD_RATE)
    ) response_tx_inst (
        .clk(clk),
        .rst_n(rst_n),
        .send(response_send),
        .status(status_code),
        .seq(response_sequence),
        .tx_o(uart_tx_o),
        .busy()
    );

    pwm_nco #(
        .CLK_FREQ_HZ(CLK_FREQ_HZ)
    ) pwm_inst (
        .clk(clk),
        .rst_n(rst_n),
        .config_valid(config_valid),
        .frequency_hz(frequency_hz),
        .duty_permille(duty_permille),
        .enable(pwm_enable),
        .pwm_out(pwm_out)
    );

    // Board-friendly diagnostics: an accepted frame toggles LED1. LED2 latches
    // an error until a later valid frame proves that the link has recovered.
    always_ff @(posedge clk) begin
        if (!rst_n) begin
            link_activity <= 1'b0;
            link_error <= 1'b0;
        end else begin
            if (config_valid) begin
                link_activity <= ~link_activity;
                link_error <= 1'b0;
            end else if (parser_error || uart_framing_error) begin
                link_error <= 1'b1;
            end
        end
    end

    logic unused_last_sequence;
    assign unused_last_sequence = &{1'b0, last_sequence};

    // PS boot support only (see the port comment above) -- boots the PL from
    // QSPI flash via a Vitis-built FSBL; not used by any PL logic here.
    generate
        if (INCLUDE_PS) begin : gen_ps
            zynq_ps_wrapper zynq_ps_inst (
                .FIXED_IO_mio(FIXED_IO_mio),
                .FIXED_IO_ps_clk(FIXED_IO_ps_clk),
                .FIXED_IO_ps_porb(FIXED_IO_ps_porb),
                .FIXED_IO_ps_srstb(FIXED_IO_ps_srstb)
            );
        end
    endgenerate
endmodule
