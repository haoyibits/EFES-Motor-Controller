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
    logic [31:0] phase_accumulator;
    logic [31:0] phase_step;
    logic [31:0] duty_threshold;
    logic        output_enabled;
    logic        duty_always_high;

    // frequency_hz/duty_permille -> phase_step/duty_threshold needs a divide
    // by CLK_FREQ_HZ / 1000 that is far too wide to close timing as
    // combinational logic in one cycle at 50 MHz. config_valid only pulses
    // once per accepted UART frame (roughly every millisecond), so run a
    // serial (one-bit-per-cycle) divider instead of a single-cycle one; the
    // ~64-cycle latency this adds is negligible next to the frame period.
    // frequency_hz/duty_permille * 2^32 is just those bits shifted up, so no
    // multiplier is needed to build the dividend.
    logic [63:0] freq_dividend;
    logic [63:0] duty_dividend;
    logic [63:0] freq_quotient;
    logic [63:0] duty_quotient;
    logic        freq_busy, freq_done;
    logic        duty_busy, duty_done;
    logic        divide_busy;
    logic        divide_done;
    logic        enable_latched;
    logic        duty_always_high_latched;

    assign freq_dividend = {frequency_hz, 32'b0};
    assign duty_dividend = {16'b0, duty_permille, 32'b0};
    assign divide_busy   = freq_busy || duty_busy;
    assign divide_done   = freq_done && duty_done;

    serial_divider #(.WIDTH(64)) freq_divider (
        .clk      (clk),
        .rst_n    (rst_n),
        .start    (config_valid),
        .dividend (freq_dividend),
        .divisor  (64'(CLK_FREQ_HZ)),
        .quotient (freq_quotient),
        .busy     (freq_busy),
        .done     (freq_done)
    );

    serial_divider #(.WIDTH(64)) duty_divider (
        .clk      (clk),
        .rst_n    (rst_n),
        .start    (config_valid),
        .dividend (duty_dividend),
        .divisor  (64'd1000),
        .quotient (duty_quotient),
        .busy     (duty_busy),
        .done     (duty_done)
    );

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            enable_latched           <= 1'b0;
            duty_always_high_latched <= 1'b0;
        end else if (config_valid && !divide_busy) begin
            enable_latched           <= enable;
            duty_always_high_latched <= (duty_permille == 16'd1000);
        end
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            phase_accumulator <= 32'd0;
            phase_step        <= 32'd0;
            duty_threshold    <= 32'd0;
            output_enabled    <= 1'b0;
            duty_always_high  <= 1'b0;
            pwm_out           <= 1'b0;
        end else begin
            if (divide_done) begin
                phase_accumulator <= 32'd0;
                phase_step        <= freq_quotient[31:0];
                duty_threshold    <= duty_quotient[31:0];
                output_enabled    <= enable_latched;
                duty_always_high  <= duty_always_high_latched;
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
