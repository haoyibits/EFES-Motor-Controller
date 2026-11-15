`timescale 1ns / 1ps

// Builds and shifts out the 7-byte ACK/NACK response frame:
//   AA 55 <version=01> <status> <sequence> <crc16_lo> <crc16_hi>
// `send` is a one-cycle pulse; `status`/`sequence` only need to be valid on
// that cycle since they are latched immediately.
module response_frame_tx #(
    parameter integer CLK_FREQ_HZ = 50_000_000,
    parameter integer BAUD_RATE   = 115_200
) (
    input  logic       clk,
    input  logic       rst_n,
    input  logic       send,
    input  logic [7:0] status,
    input  logic [7:0] seq,
    output logic       tx_o,
    output logic       busy
);
    import crc16_pkg::crc16_next;

    localparam logic [7:0] VERSION = 8'h01;

    logic [7:0]  status_latched;
    logic [7:0]  sequence_latched;
    logic [15:0] crc;
    logic [2:0]  byte_index;
    logic        seen_busy;
    logic        tx_start;
    logic        tx_busy;
    logic [7:0]  tx_data;

    typedef enum logic [1:0] {ST_IDLE, ST_WAIT_BYTE} state_t;
    state_t state;

    assign crc = crc16_next(crc16_next(crc16_next(16'hFFFF, VERSION), status_latched), sequence_latched);

    always_comb begin
        case (byte_index)
            3'd0:    tx_data = 8'hAA;
            3'd1:    tx_data = 8'h55;
            3'd2:    tx_data = VERSION;
            3'd3:    tx_data = status_latched;
            3'd4:    tx_data = sequence_latched;
            3'd5:    tx_data = crc[7:0];
            3'd6:    tx_data = crc[15:8];
            default: tx_data = 8'h00;
        endcase
    end

    uart_tx #(
        .CLK_FREQ_HZ(CLK_FREQ_HZ),
        .BAUD_RATE(BAUD_RATE)
    ) uart_tx_inst (
        .clk   (clk),
        .rst_n (rst_n),
        .data  (tx_data),
        .start (tx_start),
        .tx    (tx_o),
        .busy  (tx_busy)
    );

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            state            <= ST_IDLE;
            byte_index       <= 3'd0;
            busy             <= 1'b0;
            tx_start         <= 1'b0;
            seen_busy        <= 1'b0;
            status_latched   <= 8'd0;
            sequence_latched <= 8'd0;
        end else begin
            tx_start <= 1'b0;

            case (state)
                ST_IDLE: begin
                    busy <= 1'b0;
                    if (send) begin
                        status_latched   <= status;
                        sequence_latched <= seq;
                        byte_index       <= 3'd0;
                        busy             <= 1'b1;
                        tx_start         <= 1'b1;
                        seen_busy        <= 1'b0;
                        state            <= ST_WAIT_BYTE;
                    end
                end

                ST_WAIT_BYTE: begin
                    if (tx_busy) begin
                        seen_busy <= 1'b1;
                    end else if (seen_busy) begin
                        seen_busy <= 1'b0;
                        if (byte_index == 3'd6) begin
                            state <= ST_IDLE;
                        end else begin
                            byte_index <= byte_index + 1'b1;
                            tx_start   <= 1'b1;
                        end
                    end
                end

                default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
