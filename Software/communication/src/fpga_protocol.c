/**
 * @file fpga_protocol.c
 * @brief Platform-independent FPGA wire protocol encoder.
 */

#include "fpga_protocol.h"

uint16_t fpga_protocol_crc16_ccitt(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFU;

    if ((data == NULL) && (length != 0U)) {
        return 0U;
    }

    for (size_t i = 0U; i < length; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1) ^ 0x1021U);
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

size_t fpga_protocol_encode_pwm(uint8_t sequence,
                                uint32_t frequency_hz,
                                uint16_t duty_permille,
                                uint8_t enable,
                                uint8_t frame[FPGA_PROTOCOL_PWM_FRAME_SIZE])
{
    if ((frame == NULL) ||
        (frequency_hz < FPGA_PROTOCOL_MIN_FREQUENCY_HZ) ||
        (frequency_hz > FPGA_PROTOCOL_MAX_FREQUENCY_HZ) ||
        (duty_permille > FPGA_PROTOCOL_MAX_DUTY_PERMILLE)) {
        return 0U;
    }

    frame[0] = FPGA_PROTOCOL_SOF_0;
    frame[1] = FPGA_PROTOCOL_SOF_1;
    frame[2] = FPGA_PROTOCOL_VERSION;
    frame[3] = FPGA_PROTOCOL_CMD_SET_PWM;
    frame[4] = FPGA_PROTOCOL_PWM_PAYLOAD_SIZE;
    frame[5] = sequence;
    frame[6] = (uint8_t)(frequency_hz & 0xFFU);
    frame[7] = (uint8_t)((frequency_hz >> 8) & 0xFFU);
    frame[8] = (uint8_t)((frequency_hz >> 16) & 0xFFU);
    frame[9] = (uint8_t)((frequency_hz >> 24) & 0xFFU);
    frame[10] = (uint8_t)(duty_permille & 0xFFU);
    frame[11] = (uint8_t)((duty_permille >> 8) & 0xFFU);
    frame[12] = (enable != 0U) ? FPGA_PROTOCOL_FLAG_ENABLE : 0U;

    const uint16_t crc = fpga_protocol_crc16_ccitt(&frame[2], 11U);
    frame[13] = (uint8_t)(crc & 0xFFU);
    frame[14] = (uint8_t)((crc >> 8) & 0xFFU);
    return FPGA_PROTOCOL_PWM_FRAME_SIZE;
}
