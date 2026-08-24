`timescale 1ns / 1ps

module zynq_uart_pwm_top #(
    parameter integer CLK_FREQ_HZ = 50_000_000,
    parameter integer BAUD_RATE   = 115_200
) (
    input  logic clk,
    input  logic rst_n,
    input  logic uart_rx_i,
    output logic pwm_out,
    output logic link_activity,
    output logic link_error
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
        .frame_error(parser_error)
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
endmodule
