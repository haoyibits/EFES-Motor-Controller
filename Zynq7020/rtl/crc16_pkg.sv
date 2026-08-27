`timescale 1ns / 1ps

// CRC-16/CCITT-FALSE (init 0xFFFF, poly 0x1021), shared by the request-frame
// parser and the response-frame transmitter so both sides compute it the
// same way.
package crc16_pkg;
    function automatic logic [15:0] crc16_next(
        input logic [15:0] crc_in,
        input logic [7:0]  data_in
    );
        logic [15:0] value;
        begin
            value = crc_in ^ {data_in, 8'h00};
            for (int i = 0; i < 8; i++) begin
                if (value[15])
                    value = (value << 1) ^ 16'h1021;
                else
                    value = value << 1;
            end
            crc16_next = value;
        end
    endfunction
endpackage
