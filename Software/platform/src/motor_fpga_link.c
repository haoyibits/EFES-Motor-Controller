/**
 ******************************************************************************
 * @file           : motor_fpga_link.c
 * @author         : Haoyi Chen
 * @date           : 2025-08-23
 * @brief          : UART link that sends PWM commands to the FPGA
 ******************************************************************************
 * @details
 * This file owns the USART2 handle for the Zynq link and encodes and sends
 * SET_PWM frames defined in fpga_protocol.h.
 ******************************************************************************
 */

#include "motor_fpga_link.h"
#include "bsp.h"
#include "uart.h"
#include "fpga_protocol.h"
#include "SEGGER_RTT.h"

/* UART handle for FPGA communication */
static UART_HandleTypeDef huart_fpga;

/**
 * @brief Initialize UART for FPGA communication
 * 
 * @details Configures UART2 for FPGA communication at 115200 baud
 */
DriverStatus motor_uart_init(void)
{
    /* Configure UART pins for FPGA communication */
    UART_PinConfig uart_pins = {
        .tx_port = FPGA_UART_TX_PORT,
        .tx_pin = FPGA_UART_TX_PIN,
        .rx_port = FPGA_UART_RX_PORT,
        .rx_pin = FPGA_UART_RX_PIN,
        .alt_func = 7                   // AF7 for UART2
    };
    
    /* Configure UART initialization structure */
    huart_fpga.Instance = USART2;                     // Use USART2 peripheral
    huart_fpga.Init.BaudRate = 115200;                // 115200 baud rate
    huart_fpga.Init.WordLength = UART_WORDLENGTH_8B;  // 8 data bits
    huart_fpga.Init.StopBits = UART_STOPBITS_1;       // 1 stop bit
    huart_fpga.Init.Parity = UART_PARITY_NONE;        // No parity
    huart_fpga.Init.Mode = UART_MODE_TX_RX;           // TX/RX mode
    huart_fpga.Init.HardwareFlowControl = UART_HWCONTROL_NONE; // No flow control
    
    /* Initialize UART */
    return uart_init(&huart_fpga, &uart_pins);
}

/**
 * @brief Send motor parameters to FPGA via UART
 * 
 * @details Transmits PWM frequency and duty cycle to the FPGA using the
 *          versioned integer wire protocol. Direction remains on STM32 GPIO.
 */
DriverStatus motor_send_fpga_packet(float frequency,
                                    float duty_cycle,
                                    uint8_t enable)
{
    static uint8_t sequence = 0U;
    uint8_t frame[FPGA_PROTOCOL_PWM_FRAME_SIZE];

    if ((frequency < (float)FPGA_PROTOCOL_MIN_FREQUENCY_HZ) ||
        (frequency > (float)FPGA_PROTOCOL_MAX_FREQUENCY_HZ) ||
        (duty_cycle < 0.0f) || (duty_cycle > 100.0f)) {
        SEGGER_RTT_printf(0, "FPGA command rejected: invalid PWM parameters\r\n");
        return DRIVER_STATUS_OUT_OF_RANGE;
    }

    const uint32_t frequency_hz = (uint32_t)(frequency + 0.5f);
    const uint16_t duty_permille = (uint16_t)(duty_cycle * 10.0f + 0.5f);
    const size_t frame_size = fpga_protocol_encode_pwm(
        sequence, frequency_hz, duty_permille, enable, frame);

    if (frame_size == 0U) {
        SEGGER_RTT_printf(0, "FPGA command encoding failed\r\n");
        return DRIVER_STATUS_IO_ERROR;
    }

    const DriverStatus status = uart_transmit(
        &huart_fpga, frame, (uint16_t)frame_size, 1000U);

    SEGGER_RTT_printf(0,
                     "FPGA command %s: freq=%luHz, duty=%u.%u%%, seq=%u\r\n",
                     (status == DRIVER_STATUS_OK) ? "sent" : "failed",
                     (unsigned long)frequency_hz,
                     (unsigned int)(duty_permille / 10U),
                     (unsigned int)(duty_permille % 10U),
                     (unsigned int)sequence);
    ++sequence;
    return status;
}

void motor_send_fpga_command(float frequency, float duty_cycle)
{
    (void)motor_send_fpga_packet(frequency, duty_cycle, 1U);
}
