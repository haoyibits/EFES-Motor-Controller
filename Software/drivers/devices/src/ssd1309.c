/**
 ******************************************************************************
 * @file           : ssd1309.c
 * @author         : Haoyi Chen
 * @brief          : Implementation of SSD1309 OLED display driver
 ******************************************************************************
 * @details
 * This file contains the implementation of SSD1309 OLED display functions
 * built on top of the generic I2C driver.
 ******************************************************************************
 */

#include <stddef.h>

#include "i2c.h"
#include "ssd1309.h"


/**
 * @brief Initialize SSD1309 OLED display
 * 
 * @param init SSD1309 initialization parameters
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_init(SSD1309_InitTypeDef *init) {
    if ((init == NULL) || (init->I2Cx == NULL)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }

    DriverStatus status;

    /* Check if device is ready */
    status = ssd1309_is_ready(init, 3);
    if (status != DRIVER_STATUS_OK) return status;

    /* Display OFF */
    status = ssd1309_send_command(init, SSD1309_DISPLAYOFF);
    if (status != DRIVER_STATUS_OK) return status;

    /* Set display clock divide ratio */
    status = ssd1309_send_command(init, SSD1309_SETDISPLAYCLOCKDIV);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0x80); // Default divide ratio
    if (status != DRIVER_STATUS_OK) return status;

    /* Set multiplex ratio */
    status = ssd1309_send_command(init, SSD1309_SETMULTIPLEX);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, SSD1309_HEIGHT - 1); // 64-1 = 63
    if (status != DRIVER_STATUS_OK) return status;

    /* Set display offset */
    status = ssd1309_send_command(init, SSD1309_SETDISPLAYOFFSET);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0x00); // No offset
    if (status != DRIVER_STATUS_OK) return status;

    /* Set start line address */
    status = ssd1309_send_command(init, SSD1309_SETSTARTLINE | 0x00);
    if (status != DRIVER_STATUS_OK) return status;

    /* Enable charge pump */
    status = ssd1309_send_command(init, SSD1309_CHARGEPUMP);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0x14); // Enable
    if (status != DRIVER_STATUS_OK) return status;

    /* Set memory addressing mode */
    status = ssd1309_send_command(init, SSD1309_MEMORYMODE);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0x00); // Horizontal addressing mode
    if (status != DRIVER_STATUS_OK) return status;

    /* Set segment re-map */
    status = ssd1309_send_command(init, SSD1309_SEGREMAP | 0x01); // Column address 127 mapped to SEG0
    if (status != DRIVER_STATUS_OK) return status;

    /* Set COM output scan direction */
    status = ssd1309_send_command(init, SSD1309_COMSCANDEC); // Scan from COM[N] to COM0
    if (status != DRIVER_STATUS_OK) return status;

    /* Set COM pins hardware configuration */
    status = ssd1309_send_command(init, SSD1309_SETCOMPINS);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0x12); // Alternative COM pin config, disable left/right remap
    if (status != DRIVER_STATUS_OK) return status;

    /* Set contrast */
    status = ssd1309_set_contrast(init, init->Contrast);
    if (status != DRIVER_STATUS_OK) return status;

    /* Set pre-charge period */
    status = ssd1309_send_command(init, SSD1309_SETPRECHARGE);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0xF1); // Phase 1: 1 DCLK, Phase 2: 15 DCLK
    if (status != DRIVER_STATUS_OK) return status;

    /* Set VCOM deselect level */
    status = ssd1309_send_command(init, SSD1309_SETVCOMDETECT);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0x40); // 0.77*VCC
    if (status != DRIVER_STATUS_OK) return status;

    /* Display entire RAM contents */
    status = ssd1309_send_command(init, SSD1309_DISPLAYALLON_RESUME);
    if (status != DRIVER_STATUS_OK) return status;

    /* Set normal/inverted display */
    status = ssd1309_invert_display(init, init->InvertDisplay);
    if (status != DRIVER_STATUS_OK) return status;

    /* Clear display */
    status = ssd1309_clear_display(init);
    if (status != DRIVER_STATUS_OK) return status;

    /* Display ON */
    return ssd1309_send_command(init, SSD1309_DISPLAYON);
}

/**
 * @brief Send command to SSD1309 display
 * 
 * @param init SSD1309 configuration
 * @param cmd Command to send
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_send_command(SSD1309_InitTypeDef *init, uint8_t cmd) {
    if ((init == NULL) || (init->I2Cx == NULL)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }
    uint8_t data[2];
    data[0] = 0x00; // Control byte: Co=0, D/C=0 (command)
    data[1] = cmd;
    
    return i2c_write(init->I2Cx, init->DevAddress, data, 2,
                     init->I2CTimeoutCycles);
}

/**
 * @brief Send data to SSD1309 display
 * 
 * @param init SSD1309 configuration
 * @param data Data buffer pointer
 * @param size Data size
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_send_data(SSD1309_InitTypeDef *init,
                               const uint8_t *data, uint16_t size) {
    /* Check parameters */
    if ((init == NULL) || (init->I2Cx == NULL) || (data == NULL) ||
        (size == 0U) || (size > SSD1309_WIDTH)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }
    
    /* Prepare data with control byte */
    uint8_t buffer[SSD1309_WIDTH + 1U];
    buffer[0] = 0x40; // Control byte: Co=0, D/C=1 (data)
    
    for (uint16_t i = 0; i < size; i++) {
        buffer[i + 1] = data[i];
    }
    
    return i2c_write(init->I2Cx, init->DevAddress, buffer, size + 1U,
                     init->I2CTimeoutCycles);
}

/**
 * @brief Clear entire display
 * 
 * @param init SSD1309 configuration
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_clear_display(SSD1309_InitTypeDef *init) {
    DriverStatus status;

    /* Set column address range */
    status = ssd1309_send_command(init, SSD1309_COLUMNADDR);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0);     // Start column
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, SSD1309_WIDTH - 1); // End column
    if (status != DRIVER_STATUS_OK) return status;

    /* Set page address range */
    status = ssd1309_send_command(init, SSD1309_PAGEADDR);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, 0);     // Start page
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, SSD1309_PAGES - 1); // End page
    if (status != DRIVER_STATUS_OK) return status;

    /* Clear display data in chunks to avoid large stack allocation */
    uint8_t clear_data[64]; // Clear 64 bytes at a time
    for (uint16_t i = 0; i < 64; i++) {
        clear_data[i] = 0x00;
    }

    /* Send clear data (128*64/8 = 1024 bytes total) */
    for (uint16_t chunk = 0; chunk < (SSD1309_WIDTH * SSD1309_HEIGHT / 8) / 64; chunk++) {
        status = ssd1309_send_data(init, clear_data, 64);
        if (status != DRIVER_STATUS_OK) {
            return status;
        }
    }

    return DRIVER_STATUS_OK;
}

/**
 * @brief Set display contrast
 * 
 * @param init SSD1309 configuration
 * @param contrast Contrast value (0-255)
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_set_contrast(SSD1309_InitTypeDef *init, uint8_t contrast) {
    DriverStatus status = ssd1309_send_command(init, SSD1309_SETCONTRAST);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, contrast);
    if (status != DRIVER_STATUS_OK) return status;

    /* Update stored contrast value */
    init->Contrast = contrast;

    return DRIVER_STATUS_OK;
}

/**
 * @brief Turn display on/off
 * 
 * @param init SSD1309 configuration
 * @param state Display state (0=off, 1=on)
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_display_on_off(SSD1309_InitTypeDef *init, uint8_t state) {
    if (state) {
        return ssd1309_send_command(init, SSD1309_DISPLAYON);
    } else {
        return ssd1309_send_command(init, SSD1309_DISPLAYOFF);
    }
}

/**
 * @brief Invert display
 * 
 * @param init SSD1309 configuration
 * @param invert Invert state (0=normal, 1=inverted)
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_invert_display(SSD1309_InitTypeDef *init, uint8_t invert) {
    DriverStatus result;
    
    if (invert) {
        result = ssd1309_send_command(init, SSD1309_INVERTDISPLAY);
    } else {
        result = ssd1309_send_command(init, SSD1309_NORMALDISPLAY);
    }
    
    if (result == 0) {
        /* Update stored invert state */
        init->InvertDisplay = invert;
    }
    
    return result;
}

/**
 * @brief Set cursor position
 * 
 * @param init SSD1309 configuration
 * @param column Column position (0-127)
 * @param page Page position (0-7)
 * @return DriverStatus DRIVER_STATUS_OK on success, otherwise an error code
 */
DriverStatus ssd1309_set_cursor(SSD1309_InitTypeDef *init, uint8_t column, uint8_t page) {
    DriverStatus status;

    /* Check bounds */
    if (column >= SSD1309_WIDTH || page >= SSD1309_PAGES) {
        return DRIVER_STATUS_OUT_OF_RANGE;
    }

    /* Set column address */
    status = ssd1309_send_command(init, SSD1309_COLUMNADDR);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, column);       // Start column
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, SSD1309_WIDTH - 1); // End column
    if (status != DRIVER_STATUS_OK) return status;

    /* Set page address */
    status = ssd1309_send_command(init, SSD1309_PAGEADDR);
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, page);         // Start page
    if (status != DRIVER_STATUS_OK) return status;
    status = ssd1309_send_command(init, SSD1309_PAGES - 1); // End page
    if (status != DRIVER_STATUS_OK) return status;

    return DRIVER_STATUS_OK;
}

/**
 * @brief Check if SSD1309 device is ready
 * 
 * @param init SSD1309 configuration
 * @param trials Number of attempts
 * @return DriverStatus DRIVER_STATUS_OK if the device responds, otherwise an error code
 */
DriverStatus ssd1309_is_ready(SSD1309_InitTypeDef *init, uint8_t trials) {
    if ((init == NULL) || (init->I2Cx == NULL)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }
    return i2c_is_ready(init->I2Cx, init->DevAddress, trials,
                        init->I2CTimeoutCycles);
}
