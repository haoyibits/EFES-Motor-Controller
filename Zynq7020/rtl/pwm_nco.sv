`timescale 1ns / 1ps

module pwm_nco #(
    parameter integer CLK_FREQ_HZ = 50_000_000
) (
    input  logic        clk,
    input  logic        rst_n,
    input  logic        config_valid,
    input  logic [31:0] frequency_hz,
    input  logic [15:0] duty_permille,
    input  logic        enable,
    output logic        pwm_out
);
    localparam [63:0] PHASE_SCALE = 64'd4294967296;

    logic [31:0] phase_accumulator;
    logic [31:0] phase_step;
    logic [31:0] duty_threshold;
    logic        output_enabled;
    logic        duty_always_high;

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            phase_accumulator <= 32'd0;
            phase_step        <= 32'd0;
            duty_threshold    <= 32'd0;
            output_enabled    <= 1'b0;
            duty_always_high  <= 1'b0;
            pwm_out           <= 1'b0;
        end else begin
            if (config_valid) begin
                phase_accumulator <= 32'd0;
                phase_step <= (frequency_hz * PHASE_SCALE) / CLK_FREQ_HZ;
                duty_threshold <= (duty_permille * PHASE_SCALE) / 1000;
                output_enabled <= enable;
                duty_always_high <= (duty_permille == 16'd1000);
            end else if (output_enabled) begin
                phase_accumulator <= phase_accumulator + phase_step;
            end else begin
                phase_accumulator <= 32'd0;
            end

            if (!output_enabled || (duty_threshold == 32'd0))
                pwm_out <= 1'b0;
            else if (duty_always_high)
                pwm_out <= 1'b1;
            else
                pwm_out <= (phase_accumulator < duty_threshold);
        end
    end
endmodule
