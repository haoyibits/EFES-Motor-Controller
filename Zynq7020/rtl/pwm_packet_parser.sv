`timescale 1ns / 1ps

module pwm_packet_parser (
    input  logic        clk,
    input  logic        rst_n,
    input  logic [7:0]  rx_data,
    input  logic        rx_valid,
    output logic [31:0] frequency_hz,
    output logic [15:0] duty_permille,
    output logic        pwm_enable,
    output logic [7:0]  last_sequence,
    output logic        config_valid,
    output logic        frame_error,
    output logic [7:0]  status_code,
    output logic [7:0]  response_sequence
);
    import crc16_pkg::crc16_next;

    localparam logic [7:0] STATUS_OK          = 8'h00;
    localparam logic [7:0] STATUS_ERR_CRC     = 8'h01;
    localparam logic [7:0] STATUS_ERR_RANGE   = 8'h02;
    localparam logic [7:0] STATUS_ERR_FORMAT  = 8'h03;
    localparam logic [7:0] SEQUENCE_UNKNOWN   = 8'hFF;

    typedef enum logic [3:0] {
        ST_SOF0,
        ST_SOF1,
        ST_VERSION,
        ST_COMMAND,
        ST_LENGTH,
        ST_SEQ,
        ST_PAYLOAD,
        ST_CRC_LO,
        ST_CRC_HI
    } state_t;

    state_t state;
    logic [2:0]  payload_index;
    logic [15:0] crc;
    logic [7:0]  received_crc_low;
    logic [31:0] pending_frequency;
    logic [15:0] pending_duty;
    logic [7:0]  pending_flags;
    logic [7:0]  pending_sequence;

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            state              <= ST_SOF0;
            payload_index      <= 3'd0;
            crc                <= 16'hFFFF;
            received_crc_low   <= 8'd0;
            pending_frequency  <= 32'd0;
            pending_duty       <= 16'd0;
            pending_flags      <= 8'd0;
            pending_sequence   <= 8'd0;
            frequency_hz       <= 32'd1000;
            duty_permille      <= 16'd0;
            pwm_enable         <= 1'b0;
            last_sequence      <= 8'd0;
            config_valid       <= 1'b0;
            frame_error        <= 1'b0;
            status_code        <= STATUS_OK;
            response_sequence  <= SEQUENCE_UNKNOWN;
        end else begin
            config_valid <= 1'b0;
            frame_error  <= 1'b0;

            if (rx_valid) begin
                case (state)
                    ST_SOF0: begin
                        if (rx_data == 8'hAA)
                            state <= ST_SOF1;
                    end

                    ST_SOF1: begin
                        if (rx_data == 8'h55)
                            state <= ST_VERSION;
                        else if (rx_data != 8'hAA)
                            state <= ST_SOF0;
                    end

                    ST_VERSION: begin
                        if (rx_data == 8'h01) begin
                            crc <= crc16_next(16'hFFFF, rx_data);
                            state <= ST_COMMAND;
                        end else begin
                            frame_error       <= 1'b1;
                            status_code       <= STATUS_ERR_FORMAT;
                            response_sequence <= SEQUENCE_UNKNOWN;
                            state             <= ST_SOF0;
                        end
                    end

                    ST_COMMAND: begin
                        if (rx_data == 8'h01) begin
                            crc <= crc16_next(crc, rx_data);
                            state <= ST_LENGTH;
                        end else begin
                            frame_error       <= 1'b1;
                            status_code       <= STATUS_ERR_FORMAT;
                            response_sequence <= SEQUENCE_UNKNOWN;
                            state             <= ST_SOF0;
                        end
                    end

                    ST_LENGTH: begin
                        if (rx_data == 8'd7) begin
                            crc <= crc16_next(crc, rx_data);
                            state <= ST_SEQ;
                        end else begin
                            frame_error       <= 1'b1;
                            status_code       <= STATUS_ERR_FORMAT;
                            response_sequence <= SEQUENCE_UNKNOWN;
                            state             <= ST_SOF0;
                        end
                    end

                    ST_SEQ: begin
                        pending_sequence <= rx_data;
                        crc <= crc16_next(crc, rx_data);
                        payload_index <= 3'd0;
                        state <= ST_PAYLOAD;
                    end

                    ST_PAYLOAD: begin
                        crc <= crc16_next(crc, rx_data);
                        case (payload_index)
                            3'd0: pending_frequency[7:0]   <= rx_data;
                            3'd1: pending_frequency[15:8]  <= rx_data;
                            3'd2: pending_frequency[23:16] <= rx_data;
                            3'd3: pending_frequency[31:24] <= rx_data;
                            3'd4: pending_duty[7:0]        <= rx_data;
                            3'd5: pending_duty[15:8]       <= rx_data;
                            3'd6: pending_flags            <= rx_data;
                            default: ;
                        endcase

                        if (payload_index == 3'd6)
                            state <= ST_CRC_LO;
                        else
                            payload_index <= payload_index + 1'b1;
                    end

                    ST_CRC_LO: begin
                        received_crc_low <= rx_data;
                        state <= ST_CRC_HI;
                    end

                    ST_CRC_HI: begin
                        state <= ST_SOF0;
                        if ({rx_data, received_crc_low} != crc) begin
                            frame_error       <= 1'b1;
                            status_code       <= STATUS_ERR_CRC;
                            response_sequence <= pending_sequence;
                        end else if ((pending_frequency < 32'd100) ||
                                     (pending_frequency > 32'd50000) ||
                                     (pending_duty > 16'd1000)) begin
                            frame_error       <= 1'b1;
                            status_code       <= STATUS_ERR_RANGE;
                            response_sequence <= pending_sequence;
                        end else begin
                            frequency_hz       <= pending_frequency;
                            duty_permille      <= pending_duty;
                            pwm_enable         <= pending_flags[0];
                            last_sequence      <= pending_sequence;
                            config_valid       <= 1'b1;
                            status_code        <= STATUS_OK;
                            response_sequence  <= pending_sequence;
                        end
                    end

                    default: state <= ST_SOF0;
                endcase
            end
        end
    end
endmodule
