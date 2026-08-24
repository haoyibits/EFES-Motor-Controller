/**
 ******************************************************************************
 * @file           : w25q128.h
 * @brief          : W25Q128 SPI flash driver
 ******************************************************************************
 */

#ifndef W25Q128_H
#define W25Q128_H

#include "driver_status.h"
#include "gpio.h"
#include "spi.h"

/**
 * @name W25Q128 SPI Command Opcodes
 * @{
 */
#define W25Q128_CMD_WRITE_ENABLE       0x06U /**< Set the write-enable-latch (WEL) bit */
#define W25Q128_CMD_WRITE_DISABLE      0x04U /**< Clear the write-enable-latch (WEL) bit */
#define W25Q128_CMD_READ_STATUS_REG1   0x05U /**< Read status register 1 (BUSY, WEL, ...) */
#define W25Q128_CMD_PAGE_PROGRAM       0x02U /**< Program up to one page (256 bytes) */
#define W25Q128_CMD_SECTOR_ERASE       0x20U /**< Erase one 4KB sector */
#define W25Q128_CMD_BLOCK_ERASE_64K    0xD8U /**< Erase one 64KB block */
#define W25Q128_CMD_CHIP_ERASE         0xC7U /**< Erase the entire chip */
#define W25Q128_CMD_READ_DATA          0x03U /**< Read data at standard SPI clock speed */
#define W25Q128_CMD_POWER_DOWN         0xB9U /**< Enter deep power-down mode */
#define W25Q128_CMD_RELEASE_POWER_DOWN 0xABU /**< Exit deep power-down mode */
#define W25Q128_CMD_JEDEC_ID           0x9FU /**< Read manufacturer and device ID */
/** @} */

/**
 * @name W25Q128 Status Register 1 Bits
 * @{
 */
#define W25Q128_STATUS_BUSY 0x01U /**< Set while an internal write/erase cycle is in progress */
#define W25Q128_STATUS_WEL  0x02U /**< Write-enable-latch: set after W25Q128_CMD_WRITE_ENABLE */
/** @} */

/**
 * @name W25Q128 Memory Geometry
 * @{
 */
#define W25Q128_PAGE_SIZE      256U       /**< Bytes per page (max per page_program call) */
#define W25Q128_SECTOR_SIZE    4096U      /**< Bytes per erase sector */
#define W25Q128_BLOCK_SIZE_64K 65536U     /**< Bytes per 64KB erase block */
#define W25Q128_CHIP_SIZE      16777216UL /**< Total chip capacity in bytes (128 Mbit) */
/** @} */

/**
 * @name W25Q128 Expected JEDEC ID
 * @{
 */
#define W25Q128_JEDEC_MANUFACTURER_ID 0xEFU   /**< Winbond manufacturer ID */
#define W25Q128_JEDEC_DEVICE_ID       0x4018U /**< W25Q128 device ID (memory type + capacity) */
/** @} */

/**
 * @name Default Poll-Loop Limits for w25q128_wait_ready()
 * @note These bound the internal polling loop while BUSY is set; pick a
 *       larger limit if the SPI clock is unusually slow.
 * @{
 */
#define W25Q128_PAGE_PROGRAM_POLL_LIMIT 100000UL     /**< Typical page program time budget */
#define W25Q128_SECTOR_ERASE_POLL_LIMIT 2000000UL    /**< Typical 4KB sector erase time budget */
#define W25Q128_BLOCK_ERASE_POLL_LIMIT  5000000UL    /**< Typical 64KB block erase time budget */
#define W25Q128_CHIP_ERASE_POLL_LIMIT   120000000UL  /**< Typical full-chip erase time budget */
/** @} */

/**
 * @brief W25Q128 device configuration: SPI bus and chip-select pin
 */
typedef struct {
    SPI_TypeDef *spi;              /**< SPI peripheral the flash chip is wired to */
    GPIO_TypeDef *cs_port;         /**< GPIO port for the chip-select pin */
    uint8_t cs_pin;                /**< Chip-select pin number (0-15) */
    uint32_t spi_timeout_cycles;   /**< Per-byte SPI timeout; 0 selects SPI_DEFAULT_TIMEOUT_CYCLES */
} W25Q128_Config_t;

/**
 * @brief Initialize the chip-select GPIO pin and wake the flash from power-down
 *
 * @param config Pointer to device configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid
 *
 * @note SPI peripheral and GPIO clocks must be enabled and spi_init() called
 *       separately before calling this function. This does not verify the
 *       JEDEC ID; call w25q128_read_jedec_id() separately if needed.
 */
DriverStatus w25q128_init(const W25Q128_Config_t *config);

/**
 * @brief Read the manufacturer and device ID (JEDEC ID command)
 *
 * @param config Pointer to device configuration
 * @param manufacturer_id Pointer to receive the 8-bit manufacturer ID
 * @param device_id Pointer to receive the 16-bit device ID
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if any pointer is invalid
 */
DriverStatus w25q128_read_jedec_id(const W25Q128_Config_t *config,
                                   uint8_t *manufacturer_id,
                                   uint16_t *device_id);

/**
 * @brief Read status register 1
 *
 * @param config Pointer to device configuration
 * @param status_register Pointer to receive the register value (W25Q128_STATUS_xxx bits)
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if any pointer is invalid
 */
DriverStatus w25q128_read_status_register(const W25Q128_Config_t *config,
                                          uint8_t *status_register);

/**
 * @brief Poll status register 1 until the BUSY bit clears
 *
 * @param config Pointer to device configuration
 * @param poll_limit Maximum number of status-register reads before giving up
 *                    (see W25Q128_xxx_POLL_LIMIT for typical values)
 * @return DriverStatus DRIVER_STATUS_OK once BUSY clears, DRIVER_STATUS_TIMEOUT
 *         if poll_limit is exhausted, DRIVER_STATUS_INVALID_ARGUMENT for bad arguments
 */
DriverStatus w25q128_wait_ready(const W25Q128_Config_t *config,
                                uint32_t poll_limit);

/**
 * @brief Set the write-enable-latch before a program/erase command
 *
 * @param config Pointer to device configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid
 */
DriverStatus w25q128_write_enable(const W25Q128_Config_t *config);

/**
 * @brief Clear the write-enable-latch
 *
 * @param config Pointer to device configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid
 */
DriverStatus w25q128_write_disable(const W25Q128_Config_t *config);

/**
 * @brief Read data starting at a byte address
 *
 * @param config Pointer to device configuration
 * @param address Start address (0 to W25Q128_CHIP_SIZE-1)
 * @param buffer Pointer to the buffer that receives the read bytes
 * @param length Number of bytes to read
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_OUT_OF_RANGE if address+length
 *         exceeds W25Q128_CHIP_SIZE
 */
DriverStatus w25q128_read_data(const W25Q128_Config_t *config,
                               uint32_t address, uint8_t *buffer,
                               uint16_t length);

/**
 * @brief Program up to one page of data
 *
 * @param config Pointer to device configuration
 * @param address Start address; must not cross a W25Q128_PAGE_SIZE boundary
 * @param buffer Pointer to the data to program
 * @param length Number of bytes to program (at most W25Q128_PAGE_SIZE)
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         for bad arguments, DRIVER_STATUS_OUT_OF_RANGE if the write would
 *         cross a page boundary or exceed W25Q128_CHIP_SIZE
 *
 * @note The target region must already be erased (all 0xFF); this function
 *       automatically issues w25q128_write_enable() and waits for completion.
 */
DriverStatus w25q128_page_program(const W25Q128_Config_t *config,
                                  uint32_t address, const uint8_t *buffer,
                                  uint16_t length);

/**
 * @brief Erase one 4KB sector
 *
 * @param config Pointer to device configuration
 * @param address Any address within the sector to erase
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid, DRIVER_STATUS_OUT_OF_RANGE if address is
 *         beyond W25Q128_CHIP_SIZE
 */
DriverStatus w25q128_sector_erase(const W25Q128_Config_t *config,
                                  uint32_t address);

/**
 * @brief Erase one 64KB block
 *
 * @param config Pointer to device configuration
 * @param address Any address within the block to erase
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid, DRIVER_STATUS_OUT_OF_RANGE if address is
 *         beyond W25Q128_CHIP_SIZE
 */
DriverStatus w25q128_block_erase_64k(const W25Q128_Config_t *config,
                                     uint32_t address);

/**
 * @brief Erase the entire chip
 *
 * @param config Pointer to device configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid
 *
 * @note Can take minutes; see W25Q128_CHIP_ERASE_POLL_LIMIT
 */
DriverStatus w25q128_chip_erase(const W25Q128_Config_t *config);

/**
 * @brief Enter deep power-down mode
 *
 * @param config Pointer to device configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid
 *
 * @note No other command except w25q128_wake_up() is recognized while powered down
 */
DriverStatus w25q128_power_down(const W25Q128_Config_t *config);

/**
 * @brief Exit deep power-down mode
 *
 * @param config Pointer to device configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if config is invalid
 */
DriverStatus w25q128_wake_up(const W25Q128_Config_t *config);

/**
 * @brief Check whether an internal write/erase cycle is in progress
 *
 * @param config Pointer to device configuration
 * @param is_busy Pointer to receive 1 if BUSY is set, 0 otherwise
 * @return DriverStatus DRIVER_STATUS_OK on success, DRIVER_STATUS_INVALID_ARGUMENT
 *         if any pointer is invalid
 */
DriverStatus w25q128_is_busy(const W25Q128_Config_t *config,
                             uint8_t *is_busy);

#endif /* W25Q128_H */
