`timescale 1ns / 1ps

module uart_tx #(
    parameter integer CLK_FREQ_HZ = 50_000_000,
    parameter integer BAUD_RATE   = 115_200
) (
    input  logic       clk,
    input  logic       rst_n,
    input  logic [7:0] data,
    input  logic       start,
    output logic       tx,
    output logic       busy
);
    localparam integer CLKS_PER_BIT = CLK_FREQ_HZ / BAUD_RATE;

    typedef enum logic [1:0] {
        ST_IDLE,
        ST_START,
        ST_DATA,
        ST_STOP
    } state_t;

    state_t      state;
    logic [31:0] clock_count;
    logic [2:0]  bit_index;
    logic [7:0]  shift_reg;

    initial begin
        if (CLKS_PER_BIT < 4)
            $error("CLK_FREQ_HZ/BAUD_RATE must be at least 4");
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            tx          <= 1'b1;
            busy        <= 1'b0;
            state       <= ST_IDLE;
            clock_count <= 32'd0;
            bit_index   <= 3'd0;
            shift_reg   <= 8'd0;
        end else begin
            case (state)
                ST_IDLE: begin
                    tx <= 1'b1;
                    if (start) begin
                        shift_reg   <= data;
                        busy        <= 1'b1;
                        clock_count <= 32'd0;
                        state       <= ST_START;
                    end else begin
                        busy <= 1'b0;
                    end
                end

                ST_START: begin
                    tx <= 1'b0;
                    if (clock_count == CLKS_PER_BIT - 1) begin
                        clock_count <= 32'd0;
                        bit_index   <= 3'd0;
                        state       <= ST_DATA;
                    end else begin
                        clock_count <= clock_count + 1'b1;
                    end
                end

                ST_DATA: begin
                    tx <= shift_reg[bit_index];
                    if (clock_count == CLKS_PER_BIT - 1) begin
                        clock_count <= 32'd0;
                        if (bit_index == 3'd7)
                            state <= ST_STOP;
                        else
                            bit_index <= bit_index + 1'b1;
                    end else begin
                        clock_count <= clock_count + 1'b1;
                    end
                end

                ST_STOP: begin
                    tx <= 1'b1;
                    if (clock_count == CLKS_PER_BIT - 1) begin
                        clock_count <= 32'd0;
                        busy        <= 1'b0;
                        state       <= ST_IDLE;
                    end else begin
                        clock_count <= clock_count + 1'b1;
                    end
                end

                default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
