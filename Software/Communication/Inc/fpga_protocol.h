/**
 * @file fpga_protocol.h
 * @brief Wire protocol shared by the STM32 and the Zynq PWM controller.
 */

#ifndef FPGA_PROTOCOL_H
#define FPGA_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define FPGA_PROTOCOL_SOF_0             0xAAU
#define FPGA_PROTOCOL_SOF_1             0x55U
#define FPGA_PROTOCOL_VERSION           0x01U
#define FPGA_PROTOCOL_CMD_SET_PWM       0x01U
#define FPGA_PROTOCOL_PWM_PAYLOAD_SIZE  7U
#define FPGA_PROTOCOL_PWM_FRAME_SIZE    15U

#define FPGA_PROTOCOL_FLAG_ENABLE       0x01U

#define FPGA_PROTOCOL_MIN_FREQUENCY_HZ  100U
#define FPGA_PROTOCOL_MAX_FREQUENCY_HZ  50000U
#define FPGA_PROTOCOL_MAX_DUTY_PERMILLE 1000U

/**
 * PWM frame on the wire (all multi-byte integers are little-endian):
 *
 *   AA 55 | version | command | payload_len | sequence |
 *   frequency_hz:u32 | duty_permille:u16 | flags:u8 | crc16:u16
 *
 * CRC-16/CCITT-FALSE covers bytes from version through flags.
 */
size_t fpga_protocol_encode_pwm(uint8_t sequence,
                                uint32_t frequency_hz,
                                uint16_t duty_permille,
                                uint8_t enable,
                                uint8_t frame[FPGA_PROTOCOL_PWM_FRAME_SIZE]);

uint16_t fpga_protocol_crc16_ccitt(const uint8_t *data, size_t length);

#endif /* FPGA_PROTOCOL_H */
