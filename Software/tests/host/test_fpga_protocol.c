#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "fpga_protocol.h"

int main(void)
{
    uint8_t frame[FPGA_PROTOCOL_PWM_FRAME_SIZE];
    const size_t length = fpga_protocol_encode_pwm(
        0x2AU, 20000U, 375U, 1U, frame);

    assert(length == FPGA_PROTOCOL_PWM_FRAME_SIZE);
    assert(frame[0] == 0xAAU && frame[1] == 0x55U);
    assert(frame[2] == 0x01U && frame[3] == 0x01U);
    assert(frame[4] == 7U && frame[5] == 0x2AU);
    assert(frame[6] == 0x20U && frame[7] == 0x4EU);
    assert(frame[8] == 0x00U && frame[9] == 0x00U);
    assert(frame[10] == 0x77U && frame[11] == 0x01U);
    assert(frame[12] == FPGA_PROTOCOL_FLAG_ENABLE);

    const uint16_t crc = fpga_protocol_crc16_ccitt(&frame[2], 11U);
    assert(crc == 0xC271U);
    assert(frame[13] == (uint8_t)crc);
    assert(frame[14] == (uint8_t)(crc >> 8));

    assert(fpga_protocol_encode_pwm(0U, 99U, 500U, 1U, frame) == 0U);
    assert(fpga_protocol_encode_pwm(0U, 1000U, 1001U, 1U, frame) == 0U);
    return 0;
}
