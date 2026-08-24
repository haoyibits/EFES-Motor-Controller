/**
 ******************************************************************************
 * @file           : uart.h
 * @brief          : STM32F4 register-level UART driver
 ******************************************************************************
 */

#ifndef UART_H
#define UART_H

#include "driver_status.h"
#include "gpio.h"
#include "rcc.h"

/**
 * @name UART Word Length
 * @{
 */
#define UART_WORDLENGTH_8B 0x0000U     /**< 8 data bits */
#define UART_WORDLENGTH_9B USART_CR1_M /**< 9 data bits */
/** @} */

/**
 * @name UART Stop Bits
 * @{
 */
#define UART_STOPBITS_1   0x0000U          /**< 1 stop bit */
#define UART_STOPBITS_0_5 USART_CR2_STOP_0 /**< 0.5 stop bit (smartcard mode) */
#define UART_STOPBITS_2   USART_CR2_STOP_1 /**< 2 stop bits */
#define UART_STOPBITS_1_5 USART_CR2_STOP   /**< 1.5 stop bits (smartcard mode) */
/** @} */

/**
 * @name UART Parity
 * @{
 */
#define UART_PARITY_NONE 0x0000U                        /**< No parity */
#define UART_PARITY_EVEN USART_CR1_PCE                  /**< Even parity */
#define UART_PARITY_ODD  (USART_CR1_PCE | USART_CR1_PS) /**< Odd parity */
/** @} */

/**
 * @name UART Mode
 * @{
 */
#define UART_MODE_TX    USART_CR1_TE                  /**< Transmitter enabled */
#define UART_MODE_RX    USART_CR1_RE                  /**< Receiver enabled */
#define UART_MODE_TX_RX (USART_CR1_TE | USART_CR1_RE) /**< Transmitter and receiver enabled */
/** @} */

/**
 * @name UART Hardware Flow Control
 * @note Only UART_HWCONTROL_NONE is currently accepted by uart_init(); the
 *       RTS/CTS values are defined for future use but not yet implemented.
 * @{
 */
#define UART_HWCONTROL_NONE    0x0000U                           /**< No hardware flow control */
#define UART_HWCONTROL_RTS     USART_CR3_RTSE                    /**< RTS enabled */
#define UART_HWCONTROL_CTS     USART_CR3_CTSE                    /**< CTS enabled */
#define UART_HWCONTROL_RTS_CTS (USART_CR3_RTSE | USART_CR3_CTSE) /**< RTS and CTS enabled */
/** @} */

/**
 * @name UART Status Flags (USART_SR bit values, for use with uart_get_flag_status())
 * @{
 */
#define UART_FLAG_TXE  USART_SR_TXE  /**< Transmit data register empty */
#define UART_FLAG_TC   USART_SR_TC   /**< Transmission complete */
#define UART_FLAG_RXNE USART_SR_RXNE /**< Read data register not empty */
#define UART_FLAG_IDLE USART_SR_IDLE /**< Idle line detected */
#define UART_FLAG_ORE  USART_SR_ORE  /**< Overrun error */
#define UART_FLAG_NE   USART_SR_NE   /**< Noise error */
#define UART_FLAG_FE   USART_SR_FE   /**< Framing error */
#define UART_FLAG_PE   USART_SR_PE   /**< Parity error */
/** @} */

/**
 * @name UART Interrupt Sources (for use with uart_enable_interrupt()/uart_disable_interrupt())
 * @{
 */
#define UART_IT_TXE   USART_CR1_TXEIE  /**< TXE interrupt */
#define UART_IT_TC    USART_CR1_TCIE   /**< Transmission complete interrupt */
#define UART_IT_RXNE  USART_CR1_RXNEIE /**< RXNE interrupt */
#define UART_IT_IDLE  USART_CR1_IDLEIE /**< Idle line interrupt */
#define UART_IT_PE    USART_CR1_PEIE   /**< Parity error interrupt */
#define UART_IT_ERROR 0x80000000UL     /**< Pseudo-flag: also toggles USART_CR3_EIE (error interrupt) */
/** @} */

/** Poll-loop iteration cap used as a fallback if the systick millisecond
 *  timeout never trips (e.g. before systick is running). */
#define UART_FALLBACK_SPIN_LIMIT 1000000UL

/**
 * @brief UART peripheral initialization structure
 */
typedef struct {
    uint32_t BaudRate;              /**< Desired baud rate in bit/s */
    uint16_t WordLength;            /**< UART_WORDLENGTH_xxx */
    uint16_t StopBits;              /**< UART_STOPBITS_xxx */
    uint16_t Parity;                /**< UART_PARITY_xxx */
    uint16_t Mode;                  /**< UART_MODE_xxx */
    uint16_t HardwareFlowControl;   /**< Must be UART_HWCONTROL_NONE (see note above) */
} UART_InitTypeDef;

/**
 * @brief UART handle: peripheral instance, configuration, and transfer state
 */
typedef struct {
    USART_TypeDef *Instance;   /**< USART/UART peripheral (USART1, UART4, etc.) */
    UART_InitTypeDef Init;     /**< Peripheral configuration, set before calling uart_init() */
    uint8_t *pTxBuffer;        /**< Reserved for future interrupt/DMA-driven transfers */
    uint16_t TxSize;           /**< Reserved for future interrupt/DMA-driven transfers */
    uint16_t TxCount;          /**< Reserved for future interrupt/DMA-driven transfers */
    uint8_t *pRxBuffer;        /**< Reserved for future interrupt/DMA-driven transfers */
    uint16_t RxSize;           /**< Reserved for future interrupt/DMA-driven transfers */
    uint16_t RxCount;          /**< Reserved for future interrupt/DMA-driven transfers */
    uint8_t TxBusy;            /**< Set while a blocking transmit is in progress */
    uint8_t RxBusy;            /**< Set while a blocking receive is in progress */
} UART_HandleTypeDef;

/**
 * @brief GPIO pin assignment for a UART's TX/RX signals
 */
typedef struct {
    GPIO_TypeDef *tx_port;  /**< GPIO port for the TX pin */
    uint8_t tx_pin;         /**< TX pin number (0-15) */
    GPIO_TypeDef *rx_port;  /**< GPIO port for the RX pin */
    uint8_t rx_pin;         /**< RX pin number (0-15) */
    uint8_t alt_func;       /**< Alternate function number for both pins (GPIO_AF_xxx) */
} UART_PinConfig;

/**
 * @brief Initialize a UART peripheral and its TX/RX GPIO pins
 *
 * @param huart Pointer to UART handle; huart->Instance and huart->Init must
 *              be filled in by the caller before this call
 * @param pins Pointer to the TX/RX pin assignment
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if huart/pins or a configuration field is invalid, DRIVER_STATUS_OUT_OF_RANGE
 *         if the requested baud rate cannot be represented in BRR at the current pclk
 *
 * @note USART/UART clock must be enabled separately via RCC registers
 */
DriverStatus uart_init(UART_HandleTypeDef *huart,
                       const UART_PinConfig *pins);

/**
 * @brief Transmit a buffer, blocking until complete or timed out
 *
 * @param huart Pointer to UART handle
 * @param data Pointer to the data buffer to transmit
 * @param size Number of bytes to transmit
 * @param timeout_ms Timeout in milliseconds for each byte/completion wait
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_BUSY if a transmit is already in
 *         progress, DRIVER_STATUS_TIMEOUT or DRIVER_STATUS_IO_ERROR on failure
 */
DriverStatus uart_transmit(UART_HandleTypeDef *huart, const uint8_t *data,
                           uint16_t size, uint32_t timeout_ms);

/**
 * @brief Receive a buffer, blocking until complete or timed out
 *
 * @param huart Pointer to UART handle
 * @param data Pointer to the buffer that receives the read bytes
 * @param size Number of bytes to receive
 * @param timeout_ms Timeout in milliseconds for each byte wait
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_BUSY if a receive is already in
 *         progress, DRIVER_STATUS_TIMEOUT or DRIVER_STATUS_IO_ERROR on failure
 */
DriverStatus uart_receive(UART_HandleTypeDef *huart, uint8_t *data,
                          uint16_t size, uint32_t timeout_ms);

/**
 * @brief Transmit a single byte, blocking until complete or timed out
 *
 * @param huart Pointer to UART handle
 * @param data Byte to transmit
 * @param timeout_ms Timeout in milliseconds
 * @return DriverStatus see uart_transmit()
 */
DriverStatus uart_transmit_char(UART_HandleTypeDef *huart, uint8_t data,
                                uint32_t timeout_ms);

/**
 * @brief Receive a single byte, blocking until complete or timed out
 *
 * @param huart Pointer to UART handle
 * @param data Pointer to the variable that receives the byte
 * @param timeout_ms Timeout in milliseconds
 * @return DriverStatus see uart_receive()
 */
DriverStatus uart_receive_char(UART_HandleTypeDef *huart, uint8_t *data,
                               uint32_t timeout_ms);

/**
 * @brief Transmit a NUL-terminated string, blocking until complete or timed out
 *
 * @param huart Pointer to UART handle
 * @param str Pointer to the NUL-terminated string to transmit
 * @param timeout_ms Timeout in milliseconds for each byte/completion wait
 * @return DriverStatus DRIVER_STATUS_INVALID_ARGUMENT if str is NULL, empty,
 *         or longer than 0xFFFE bytes; otherwise see uart_transmit()
 */
DriverStatus uart_transmit_string(UART_HandleTypeDef *huart, const char *str,
                                  uint32_t timeout_ms);

/**
 * @brief Check whether a status flag is currently set
 *
 * @param huart Pointer to UART handle
 * @param flag One of the UART_FLAG_xxx values
 * @return uint8_t 1 if the flag is set, 0 if not set or if huart is invalid
 */
uint8_t uart_get_flag_status(const UART_HandleTypeDef *huart, uint16_t flag);

/**
 * @brief Enable one or more UART interrupt sources
 *
 * @param huart Pointer to UART handle
 * @param interrupts Bitwise OR of UART_IT_xxx values
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if huart is invalid
 *
 * @note NVIC must be configured separately to handle the interrupt
 */
DriverStatus uart_enable_interrupt(UART_HandleTypeDef *huart,
                                   uint32_t interrupts);

/**
 * @brief Disable one or more UART interrupt sources
 *
 * @param huart Pointer to UART handle
 * @param interrupts Bitwise OR of UART_IT_xxx values
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if huart is invalid
 */
DriverStatus uart_disable_interrupt(UART_HandleTypeDef *huart,
                                    uint32_t interrupts);

#endif /* UART_H */
