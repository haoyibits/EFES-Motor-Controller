`timescale 1ns / 1ps

module tb_zynq_uart_pwm;
    localparam int CLK_FREQ_HZ = 10_000_000;
    localparam int BAUD_RATE = 1_000_000;
    localparam int CLKS_PER_BIT = CLK_FREQ_HZ / BAUD_RATE;

    logic clk = 1'b0;
    logic rst_n = 1'b0;
    logic uart_rx_i = 1'b1;
    logic pwm_out;
    logic uart_tx_o;
    logic link_activity;
    logic link_error;
    logic seen_pwm_high;
    logic seen_pwm_low;
    byte unsigned frame [0:14];
    byte unsigned resp_frame [0:6];

    zynq_uart_pwm_top #(
        .CLK_FREQ_HZ(CLK_FREQ_HZ),
        .BAUD_RATE(BAUD_RATE),
        .INCLUDE_PS(1'b0)
    ) dut (
        .clk(clk),
        .rst_n(rst_n),
        .uart_rx_i(uart_rx_i),
        .pwm_out(pwm_out),
        .uart_tx_o(uart_tx_o),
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
        input logic [7:0] seq,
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
        frame[5]  = seq;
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

    task automatic uart_receive_byte(output byte unsigned value);
        @(negedge uart_tx_o);
        repeat (CLKS_PER_BIT + CLKS_PER_BIT / 2) @(posedge clk);
        for (int bit_index = 0; bit_index < 8; bit_index++) begin
            value[bit_index] = uart_tx_o;
            repeat (CLKS_PER_BIT) @(posedge clk);
        end
    endtask

    task automatic receive_response_frame;
        byte unsigned b;
        for (int index = 0; index < 7; index++) begin
            uart_receive_byte(b);
            resp_frame[index] = b;
        end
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
            begin
                receive_response_frame();
            end
        join
        repeat (5) @(posedge clk);

        assert (dut.frequency_hz == 32'd20_000)
            else $fatal(1, "frequency was not decoded");
        assert (dut.duty_permille == 16'd375)
            else $fatal(1, "duty was not decoded");
        assert (dut.last_sequence == 8'h2A)
            else $fatal(1, "sequence was not decoded");

        assert (resp_frame[0] == 8'hAA && resp_frame[1] == 8'h55)
            else $fatal(1, "ACK response header mismatch");
        assert (resp_frame[3] == 8'h00)
            else $fatal(1, "ACK response status was not OK");
        assert (resp_frame[4] == 8'h2A)
            else $fatal(1, "ACK response sequence mismatch");

        wait (dut.pwm_inst.phase_step != 32'd0);
        assert (dut.pwm_inst.phase_step == 32'd8_589_934)
            else $fatal(1, "phase_step was not computed correctly");
        assert (dut.pwm_inst.duty_threshold == 32'd1_610_612_736)
            else $fatal(1, "duty_threshold was not computed correctly");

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
        fork
            begin
                send_current_frame();
            end
            begin
                receive_response_frame();
            end
        join
        repeat (10) @(posedge clk);
        assert (dut.frequency_hz == 32'd20_000)
            else $fatal(1, "bad CRC changed the active configuration");

        assert (resp_frame[0] == 8'hAA && resp_frame[1] == 8'h55)
            else $fatal(1, "NACK response header mismatch");
        assert (resp_frame[3] == 8'h01)
            else $fatal(1, "NACK response status was not CRC error");
        assert (resp_frame[4] == 8'h2B)
            else $fatal(1, "NACK response sequence mismatch");

        $display("PASS: UART frame parsing, CRC rejection, and PWM configuration");
        $finish;
    end
endmodule
