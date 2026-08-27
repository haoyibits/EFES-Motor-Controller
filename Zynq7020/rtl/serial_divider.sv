`timescale 1ns / 1ps

// Unsigned shift-subtract divider: one quotient bit per clock cycle. Used
// where a divide-by-non-power-of-2-constant is needed but a full
// combinational divider does not fit the clock period.
module serial_divider #(
    parameter integer WIDTH = 64
) (
    input  logic             clk,
    input  logic             rst_n,
    input  logic             start,
    input  logic [WIDTH-1:0] dividend,
    input  logic [WIDTH-1:0] divisor,
    output logic [WIDTH-1:0] quotient,
    output logic             busy,
    output logic             done
);
    localparam integer CNT_WIDTH = $clog2(WIDTH);

    typedef enum logic [1:0] {
        ST_IDLE,
        ST_RUN,
        ST_DONE
    } state_t;

    state_t                  state;
    logic [CNT_WIDTH-1:0]    bit_cnt;
    logic [WIDTH-1:0]        remainder;
    logic [WIDTH-1:0]        work_quotient;
    logic [WIDTH-1:0]        divisor_reg;
    logic [WIDTH-1:0]        shifted_remainder;

    assign shifted_remainder = {remainder[WIDTH-2:0], work_quotient[WIDTH-1]};

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            state    <= ST_IDLE;
            busy     <= 1'b0;
            done     <= 1'b0;
            quotient <= '0;
        end else begin
            done <= 1'b0;

            case (state)
                ST_IDLE: begin
                    busy <= 1'b0;
                    if (start) begin
                        remainder     <= '0;
                        work_quotient <= dividend;
                        divisor_reg   <= divisor;
                        bit_cnt       <= '0;
                        busy          <= 1'b1;
                        state         <= ST_RUN;
                    end
                end

                ST_RUN: begin
                    if (shifted_remainder >= divisor_reg) begin
                        remainder     <= shifted_remainder - divisor_reg;
                        work_quotient <= {work_quotient[WIDTH-2:0], 1'b1};
                    end else begin
                        remainder     <= shifted_remainder;
                        work_quotient <= {work_quotient[WIDTH-2:0], 1'b0};
                    end

                    if (bit_cnt == WIDTH - 1) begin
                        state <= ST_DONE;
                    end else begin
                        bit_cnt <= bit_cnt + 1'b1;
                    end
                end

                ST_DONE: begin
                    quotient <= work_quotient;
                    busy     <= 1'b0;
                    done     <= 1'b1;
                    state    <= ST_IDLE;
                end

                default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
