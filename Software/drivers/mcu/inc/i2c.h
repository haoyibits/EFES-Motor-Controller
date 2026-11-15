/**
 ******************************************************************************
 * @file           : i2c.h
 * @brief          : STM32F4 register-level I2C master driver
 ******************************************************************************
 */

#ifndef I2C_H
#define I2C_H

#include "driver_status.h"
#include "stm32f407xx.h"

#define I2C_DEFAULT_TIMEOUT_CYCLES 100000U /**< Default poll-loop timeout for I2C transactions */

/**
 * @brief I2C peripheral initialization structure
 */
typedef struct {
    uint32_t ClockSpeed; /**< Bus clock speed in Hz (I2C_CLOCKSPEED_xxx, up to 400 kHz) */
    uint32_t DutyCycle;  /**< Fast-mode duty cycle (I2C_DUTYCYCLE_xxx); ignored in standard mode */
} I2C_InitTypeDef;

/**
 * @name I2C Fast-Mode Duty Cycle
 * @{
 */
#define I2C_DUTYCYCLE_2    0x00000000U /**< Tlow/Thigh = 2 */
#define I2C_DUTYCYCLE_16_9 0x00004000U /**< Tlow/Thigh = 16/9 */
/** @} */

/**
 * @name I2C Standard Clock Speeds
 * @{
 */
#define I2C_CLOCKSPEED_100KHZ 100000U /**< Standard mode */
#define I2C_CLOCKSPEED_400KHZ 400000U /**< Fast mode */
/** @} */

/**
 * @name I2C1 Pin Remap Options
 * @{
 */
#define I2C1_SCL_PIN_PB8 8U /**< I2C1_SCL on PB8 (default remap) */
#define I2C1_SDA_PIN_PB9 9U /**< I2C1_SDA on PB9 (default remap) */
#define I2C1_SCL_PIN_PB6 6U /**< I2C1_SCL on PB6 (alternate remap) */
#define I2C1_SDA_PIN_PB7 7U /**< I2C1_SDA on PB7 (alternate remap) */
/** @} */

/**
 * @name SSD1309/SSD1306-style OLED Control Bytes
 * @{
 */
#define I2C_OLED_CMD_BYTE  0x00U /**< Co=0, D/C=0: next byte is a command */
#define I2C_OLED_DATA_BYTE 0x40U /**< Co=0, D/C=1: next byte is display data */
/** @} */

/**
 * @brief Initialize an I2C peripheral as master
 *
 * @param I2Cx I2C instance (I2C1, I2C2, or I2C3)
 * @param init Pointer to I2C initialization structure
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if I2Cx/init or ClockSpeed is invalid, DRIVER_STATUS_OUT_OF_RANGE if
 *         APB1 clock is outside the 2-50MHz range required by the I2C timing registers
 *
 * @note GPIO pins must be configured separately via i2c_gpio_init()
 */
DriverStatus i2c_init(I2C_TypeDef *I2Cx, const I2C_InitTypeDef *init);

/**
 * @brief Configure the SCL/SDA GPIO pins for I2C alternate function
 *
 * @param I2Cx I2C instance (I2C1, I2C2, or I2C3)
 * @param GPIOx GPIO port shared by both pins
 * @param scl_pin SCL pin number (0-15)
 * @param sda_pin SDA pin number (0-15)
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if I2Cx/GPIOx is invalid or a pin number is out of range
 *
 * @note GPIO clock must be enabled separately via RCC registers. Pins are
 *       configured open-drain with pull-up, as required by the I2C bus.
 */
DriverStatus i2c_gpio_init(I2C_TypeDef *I2Cx, GPIO_TypeDef *GPIOx,
                           uint8_t scl_pin, uint8_t sda_pin);

/**
 * @brief Write a buffer to an I2C slave device
 *
 * @param I2Cx I2C instance
 * @param device_address 7-bit slave address (0x00-0x7F)
 * @param data Pointer to the data buffer to transmit
 * @param size Number of bytes to transmit
 * @param timeout_cycles Poll-loop iterations to wait for each bus/flag condition
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_BUSY/DRIVER_STATUS_TIMEOUT if the bus
 *         could not be acquired, DRIVER_STATUS_IO_ERROR on a bus error (NACK, etc.)
 *
 * @note If the bus is found busy, this function automatically attempts one
 *       bus recovery cycle via i2c_recover_bus() before giving up.
 */
DriverStatus i2c_write(I2C_TypeDef *I2Cx, uint8_t device_address,
                       const uint8_t *data, uint16_t size,
                       uint32_t timeout_cycles);

/**
 * @brief Read a buffer from an I2C slave device
 *
 * @param I2Cx I2C instance
 * @param device_address 7-bit slave address (0x00-0x7F)
 * @param data Pointer to the buffer that receives the read bytes
 * @param size Number of bytes to read
 * @param timeout_cycles Poll-loop iterations to wait for each bus/flag condition
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_BUSY/DRIVER_STATUS_TIMEOUT if the bus
 *         could not be acquired, DRIVER_STATUS_IO_ERROR on a bus error
 *
 * @note Follows the STM32F4 reference manual's errata-driven sequences for
 *       1-byte, 2-byte, and N-byte reads (N/ACK/STOP timing differs in each case).
 */
DriverStatus i2c_read(I2C_TypeDef *I2Cx, uint8_t device_address,
                      uint8_t *data, uint16_t size,
                      uint32_t timeout_cycles);

/**
 * @brief Probe whether an I2C slave device responds on the bus
 *
 * @param I2Cx I2C instance
 * @param device_address 7-bit slave address (0x00-0x7F)
 * @param trials Number of address-and-check attempts before giving up
 * @param timeout_cycles Poll-loop iterations to wait for each bus/flag condition
 * @return DriverStatus DRIVER_STATUS_OK if the device ACKs its address,
 *         DRIVER_STATUS_NOT_READY if all trials failed, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments
 */
DriverStatus i2c_is_ready(I2C_TypeDef *I2Cx, uint8_t device_address,
                          uint8_t trials, uint32_t timeout_cycles);

/**
 * @brief Recover a stuck I2C bus by clocking out a manual STOP condition
 *
 * @param I2Cx I2C instance
 * @return DriverStatus DRIVER_STATUS_OK once the peripheral has been
 *         reconfigured with its last-known settings, DRIVER_STATUS_INVALID_ARGUMENT
 *         if I2Cx is invalid, DRIVER_STATUS_NOT_READY if i2c_init()/i2c_gpio_init()
 *         were never called for this instance
 *
 * @details Temporarily drives SCL/SDA as open-drain GPIO outputs, pulses SCL
 *          9 times to force a misbehaving slave to release SDA, issues a
 *          manual STOP, then restores the alternate-function pin config and
 *          re-runs i2c_init() with the previously stored configuration.
 *
 * @note Called automatically by i2c_write()/i2c_read()/i2c_is_ready() when
 *       the bus is found busy; applications rarely need to call it directly.
 */
DriverStatus i2c_recover_bus(I2C_TypeDef *I2Cx);

#endif /* I2C_H */
