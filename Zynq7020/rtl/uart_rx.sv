`timescale 1ns / 1ps

module uart_rx #(
    parameter integer CLK_FREQ_HZ = 50_000_000,
    parameter integer BAUD_RATE   = 115_200
) (
    input  logic       clk,
    input  logic       rst_n,
    input  logic       rx,
    output logic [7:0] data,
    output logic       data_valid,
    output logic       framing_error
);
    localparam integer CLKS_PER_BIT = CLK_FREQ_HZ / BAUD_RATE;
    localparam integer HALF_BIT     = CLKS_PER_BIT / 2;

    typedef enum logic [1:0] {
        ST_IDLE,
        ST_START,
        ST_DATA,
        ST_STOP
    } state_t;

    (* ASYNC_REG = "TRUE" *) logic rx_meta;
    (* ASYNC_REG = "TRUE" *) logic rx_sync;
    state_t state;
    logic [31:0] clock_count;
    logic [2:0] bit_index;
    logic [7:0] shift_reg;

    initial begin
        if (CLKS_PER_BIT < 4)
            $error("CLK_FREQ_HZ/BAUD_RATE must be at least 4");
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            rx_meta <= 1'b1;
            rx_sync <= 1'b1;
        end else begin
            rx_meta <= rx;
            rx_sync <= rx_meta;
        end
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            data          <= 8'd0;
            data_valid    <= 1'b0;
            framing_error <= 1'b0;
            state         <= ST_IDLE;
            clock_count   <= 32'd0;
            bit_index     <= 3'd0;
            shift_reg     <= 8'd0;
        end else begin
            data_valid    <= 1'b0;
            framing_error <= 1'b0;

            case (state)
                ST_IDLE: begin
                    clock_count <= 32'd0;
                    if (!rx_sync)
                        state <= ST_START;
                end

                ST_START: begin
                    if (clock_count == HALF_BIT - 1) begin
                        clock_count <= 32'd0;
                        if (!rx_sync) begin
                            bit_index <= 3'd0;
                            state <= ST_DATA;
                        end else begin
                            state <= ST_IDLE;
                        end
                    end else begin
                        clock_count <= clock_count + 1'b1;
                    end
                end

                ST_DATA: begin
                    if (clock_count == CLKS_PER_BIT - 1) begin
                        clock_count <= 32'd0;
                        shift_reg[bit_index] <= rx_sync;
                        if (bit_index == 3'd7)
                            state <= ST_STOP;
                        else
                            bit_index <= bit_index + 1'b1;
                    end else begin
                        clock_count <= clock_count + 1'b1;
                    end
                end

                ST_STOP: begin
                    if (clock_count == CLKS_PER_BIT - 1) begin
                        clock_count <= 32'd0;
                        state <= ST_IDLE;
                        if (rx_sync) begin
                            data <= shift_reg;
                            data_valid <= 1'b1;
                        end else begin
                            framing_error <= 1'b1;
                        end
                    end else begin
                        clock_count <= clock_count + 1'b1;
                    end
                end

                default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
