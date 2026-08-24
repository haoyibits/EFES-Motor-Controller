`timescale 1ns / 1ps

module tb_zynq_uart_pwm;
    localparam int CLK_FREQ_HZ = 10_000_000;
    localparam int BAUD_RATE = 1_000_000;
    localparam int CLKS_PER_BIT = CLK_FREQ_HZ / BAUD_RATE;

    logic clk = 1'b0;
    logic rst_n = 1'b0;
    logic uart_rx_i = 1'b1;
    logic pwm_out;
    logic link_activity;
    logic link_error;
    logic seen_pwm_high;
    logic seen_pwm_low;
    byte unsigned frame [0:14];

    zynq_uart_pwm_top #(
        .CLK_FREQ_HZ(CLK_FREQ_HZ),
        .BAUD_RATE(BAUD_RATE)
    ) dut (
        .clk(clk),
        .rst_n(rst_n),
        .uart_rx_i(uart_rx_i),
        .pwm_out(pwm_out),
        .link_activity(link_activity),
        .link_error(link_error)
    );

    always #50 clk = ~clk;

    function automatic logic [15:0] crc16_next(
        input logic [15:0] crc_in,
        input logic [7:0] data_in
    );
        logic [15:0] value;
        value = crc_in ^ {data_in, 8'h00};
        for (int bit_index = 0; bit_index < 8; bit_index++) begin
            if (value[15])
                value = (value << 1) ^ 16'h1021;
            else
                value = value << 1;
        end
        return value;
    endfunction

    task automatic uart_send_byte(input byte unsigned value);
        uart_rx_i <= 1'b0;
        repeat (CLKS_PER_BIT) @(posedge clk);
        for (int bit_index = 0; bit_index < 8; bit_index++) begin
            uart_rx_i <= value[bit_index];
            repeat (CLKS_PER_BIT) @(posedge clk);
        end
        uart_rx_i <= 1'b1;
        repeat (CLKS_PER_BIT) @(posedge clk);
    endtask

    task automatic build_pwm_frame(
        input logic [7:0] sequence,
        input logic [31:0] frequency_hz,
        input logic [15:0] duty_permille,
        input logic enable
    );
        logic [15:0] crc;
        frame[0]  = 8'hAA;
        frame[1]  = 8'h55;
        frame[2]  = 8'h01;
        frame[3]  = 8'h01;
        frame[4]  = 8'd7;
        frame[5]  = sequence;
        frame[6]  = frequency_hz[7:0];
        frame[7]  = frequency_hz[15:8];
        frame[8]  = frequency_hz[23:16];
        frame[9]  = frequency_hz[31:24];
        frame[10] = duty_permille[7:0];
        frame[11] = duty_permille[15:8];
        frame[12] = {7'd0, enable};
        crc = 16'hFFFF;
        for (int index = 2; index <= 12; index++)
            crc = crc16_next(crc, frame[index]);
        frame[13] = crc[7:0];
        frame[14] = crc[15:8];
    endtask

    task automatic send_current_frame;
        for (int index = 0; index < 15; index++)
            uart_send_byte(frame[index]);
    endtask

    initial begin
        repeat (10) @(posedge clk);
        rst_n <= 1'b1;
        repeat (5) @(posedge clk);

        build_pwm_frame(8'h2A, 32'd20_000, 16'd375, 1'b1);
        fork
            begin
                @(posedge link_activity);
            end
            begin
                send_current_frame();
            end
        join
        repeat (5) @(posedge clk);

        assert (dut.frequency_hz == 32'd20_000)
            else $fatal(1, "frequency was not decoded");
        assert (dut.duty_permille == 16'd375)
            else $fatal(1, "duty was not decoded");
        assert (dut.last_sequence == 8'h2A)
            else $fatal(1, "sequence was not decoded");

        seen_pwm_high = 1'b0;
        seen_pwm_low = 1'b0;
        repeat (2_000) begin
            @(posedge clk);
            if (pwm_out)
                seen_pwm_high = 1'b1;
            else
                seen_pwm_low = 1'b1;
        end
        assert (seen_pwm_high && seen_pwm_low)
            else $fatal(1, "PWM output did not toggle");

        build_pwm_frame(8'h2B, 32'd10_000, 16'd500, 1'b1);
        frame[13] ^= 8'h01;
        send_current_frame();
        repeat (10) @(posedge clk);
        assert (dut.frequency_hz == 32'd20_000)
            else $fatal(1, "bad CRC changed the active configuration");

        $display("PASS: UART frame parsing, CRC rejection, and PWM configuration");
        $finish;
    end
endmodule
