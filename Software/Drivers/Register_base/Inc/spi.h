/**
 ******************************************************************************
 * @file           : spi.h
 * @author         : Haoyi Chen
 * @brief          : STM32F4 SPI register-level driver header
 ******************************************************************************
 * @details
 * This file contains SPI function declarations and constant definitions for
 * STM32F407 series microcontrollers using register-level programming.
 ******************************************************************************
 */

#ifndef SPI_H
#define SPI_H

#include "stm32f407xx.h"
#include "driver_status.h"

#define SPI_DEFAULT_TIMEOUT_CYCLES 100000U /**< Default poll-loop timeout for SPI transfers */

/**
 * @name SPI Clock Phase and Polarity
 * @{
 */
#define SPI_CPHA_1EDGE 0x0 /**< First clock transition is the first data capture edge */
#define SPI_CPHA_2EDGE 0x1 /**< Second clock transition is the first data capture edge */
#define SPI_CPOL_LOW   0x0 /**< Clock idle low */
#define SPI_CPOL_HIGH  0x1 /**< Clock idle high */
/** @} */

/**
 * @name SPI Data Frame Format
 * @{
 */
#define SPI_DATASIZE_8BIT  0x0 /**< 8-bit data frame format */
#define SPI_DATASIZE_16BIT 0x1 /**< 16-bit data frame format */
/** @} */

/**
 * @name SPI Mode
 * @{
 */
#define SPI_MODE_MASTER 0x1 /**< Master mode */
#define SPI_MODE_SLAVE  0x0 /**< Slave mode */
/** @} */

/**
 * @name SPI Prescaler
 * @{
 */
#define SPI_PRESCALER_2   0x0 /**< Baud rate = fPCLK/2 */
#define SPI_PRESCALER_4   0x1 /**< Baud rate = fPCLK/4 */
#define SPI_PRESCALER_8   0x2 /**< Baud rate = fPCLK/8 */
#define SPI_PRESCALER_16  0x3 /**< Baud rate = fPCLK/16 */
#define SPI_PRESCALER_32  0x4 /**< Baud rate = fPCLK/32 */
#define SPI_PRESCALER_64  0x5 /**< Baud rate = fPCLK/64 */
#define SPI_PRESCALER_128 0x6 /**< Baud rate = fPCLK/128 */
#define SPI_PRESCALER_256 0x7 /**< Baud rate = fPCLK/256 */
/** @} */

/**
 * @name SPI Frame Format
 * @{
 */
#define SPI_FIRSTBIT_MSB 0x0 /**< MSB transmitted first */
#define SPI_FIRSTBIT_LSB 0x1 /**< LSB transmitted first */
/** @} */

/**
 * @brief SPI Configuration Structure
 */
typedef struct {
    uint8_t mode;           /**< SPI_MODE_MASTER or SPI_MODE_SLAVE */
    uint8_t dataSize;       /**< SPI_DATASIZE_xxx */
    uint8_t clockPolarity;  /**< SPI_CPOL_xxx */
    uint8_t clockPhase;     /**< SPI_CPHA_xxx */
    uint8_t prescaler;      /**< SPI_PRESCALER_xxx */
    uint8_t firstBit;       /**< SPI_FIRSTBIT_xxx */
} SPI_Config_t;

/**
 * @brief Initialize SPI peripheral
 *
 * @param SPIx Pointer to SPI peripheral (SPI1, SPI2, SPI3, etc.)
 * @param config Pointer to SPI configuration structure
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if SPIx/config is invalid
 *
 * @note GPIO pins must be configured separately before calling this function
 */
DriverStatus spi_init(SPI_TypeDef *SPIx, const SPI_Config_t *config);

/**
 * @brief Enable SPI peripheral
 *
 * @param SPIx Pointer to SPI peripheral
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if SPIx is invalid
 */
DriverStatus spi_enable(SPI_TypeDef *SPIx);

/**
 * @brief Disable SPI peripheral
 *
 * @param SPIx Pointer to SPI peripheral
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if SPIx is invalid
 */
DriverStatus spi_disable(SPI_TypeDef *SPIx);

/**
 * @brief Transmit and receive a byte via SPI
 *
 * @param SPIx Pointer to SPI peripheral
 * @param tx_data Data byte to transmit
 * @param rx_data Pointer to receive the byte read back during the transfer
 * @param timeout_cycles Poll-loop iterations to wait for each SPI status flag
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if SPIx/rx_data is invalid, DRIVER_STATUS_TIMEOUT on timeout
 */
DriverStatus spi_transfer_byte(SPI_TypeDef *SPIx, uint8_t tx_data,
                               uint8_t *rx_data, uint32_t timeout_cycles);

/**
 * @brief Transmit data via SPI, discarding received bytes
 *
 * @param SPIx Pointer to SPI peripheral
 * @param data Pointer to the data buffer to transmit
 * @param size Number of bytes to transmit
 * @param timeout_cycles Poll-loop iterations to wait for each SPI status flag
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_TIMEOUT on timeout
 */
DriverStatus spi_transmit(SPI_TypeDef *SPIx, const uint8_t *data,
                          uint16_t size, uint32_t timeout_cycles);

/**
 * @brief Receive data via SPI, transmitting dummy bytes
 *
 * @param SPIx Pointer to SPI peripheral
 * @param data Pointer to the buffer that receives the read bytes
 * @param size Number of bytes to receive
 * @param timeout_cycles Poll-loop iterations to wait for each SPI status flag
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_TIMEOUT on timeout
 */
DriverStatus spi_receive(SPI_TypeDef *SPIx, uint8_t *data,
                         uint16_t size, uint32_t timeout_cycles);

/**
 * @brief Transmit and receive data via SPI simultaneously
 *
 * @param SPIx Pointer to SPI peripheral
 * @param tx_data Pointer to the data buffer to transmit
 * @param rx_data Pointer to the buffer that receives the read bytes
 * @param size Number of bytes to transfer
 * @param timeout_cycles Poll-loop iterations to wait for each SPI status flag
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_TIMEOUT on timeout
 */
DriverStatus spi_transfer(SPI_TypeDef *SPIx, const uint8_t *tx_data,
                          uint8_t *rx_data, uint16_t size,
                          uint32_t timeout_cycles);

/**
 * @brief Check if SPI is busy
 *
 * @param SPIx Pointer to SPI peripheral
 * @return uint8_t 1 if busy, 0 if ready or SPIx is NULL
 */
uint8_t spi_is_busy(SPI_TypeDef *SPIx);

#endif /* SPI_H */
