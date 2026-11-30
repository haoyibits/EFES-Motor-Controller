/**
 ******************************************************************************
 * @file           : motor_config_store.c
 * @author         : Haoyi Chen
 * @date           : 2025-08-23
 * @brief          : Motor configuration persistence in SPI Flash
 ******************************************************************************
 * @details
 * This file owns the live motor configuration and implements its default
 * values, checksum, validation, and W25Q128 load/save.
 ******************************************************************************
 */

#include "bsp.h"
#include "motor_config_service.h"
#include "motor_fpga_link.h"
#include "SEGGER_RTT.h"
#include <string.h>

/* Global motor configuration instance */
Motor_Config_t motor_config;

/* W25Q128 Flash configuration */
W25Q128_Config_t flash_config = {
    .spi = SPI1,
    .cs_port = W25Q128_CS_PORT,
    .cs_pin = W25Q128_CS_PIN,
    .spi_timeout_cycles = SPI_DEFAULT_TIMEOUT_CYCLES
};
static uint8_t flash_available = 0U;

/**
 * @brief Default motor configuration values
 */
static const Motor_Config_t default_motor_config = {
    .magic_number = MOTOR_CONFIG_MAGIC_NUMBER,
    .pwm_frequency = 10000.0f,       // 10kHz PWM frequency (higher for smoother motor operation)
    .pwm_duty_cycle = 50.0f,         // 50% default duty cycle
    .output_source = 0,              // Motor disabled by default
    .overcurrent_protection = 1,     // Enable overcurrent protection
    .motor_direction = 0,            // Clockwise direction
    .auto_restart_enable = 1,        // Enable auto-restart after overcurrent
    .auto_restart_delay_ms = 3000,   // 3 second restart delay
    .max_restart_attempts = 3,       // Maximum 3 restart attempts
    .motor_control_mode = MOTOR_CONTROL_MODE_PWM, // PWM control mode by default
    .pid_target_speed_percent = 50.0f, // 50% target speed
    .motor_max_rpm = 3000.0f,        // 3000 RPM maximum speed
    .speed_pid_kp = 0.05f,           // Default speed PID Kp
    .speed_pid_ki = 0.01f,           // Default speed PID Ki
    .speed_pid_kd = 0.00f,           // Default speed PID Kd
    .pid_target_revolutions = 1.0f,  // Default 1.0 revolution target distance
    .pos_pid_kp = 40.0f,             // Default position PID Kp
    .pos_pid_ki = 0.05f,             // Default position PID Ki
    .pos_pid_kd = 15.0f,             // Default position PID Kd
    .checksum = 0                    // Will be calculated
};

static uint16_t checksum_add_float(uint16_t checksum, float value)
{
    const uint8_t *bytes = (const uint8_t *)&value;
    for (size_t i = 0U; i < sizeof(float); i++) {
        checksum += bytes[i];
    }
    return checksum;
}

static const char *control_mode_name(uint8_t mode)
{
    switch (mode) {
        case MOTOR_CONTROL_MODE_PID_SPEED:
            return "PID Speed";
        case MOTOR_CONTROL_MODE_PID_POSITION:
            return "PID Position";
        case MOTOR_CONTROL_MODE_PWM:
        default:
            return "PWM";
    }
}

/**
 * @brief Calculate simple checksum for motor configuration data
 * 
 * @param config Pointer to motor configuration structure
 * @return uint16_t Calculated checksum
 */
static uint16_t motor_config_calculate_checksum(const Motor_Config_t *config)
{
    uint16_t checksum = 0;
    
    /* Calculate checksum field by field to avoid padding issues */
    checksum += config->magic_number;
    checksum = checksum_add_float(checksum, config->pwm_frequency);
    checksum = checksum_add_float(checksum, config->pwm_duty_cycle);
    checksum += config->output_source;
    checksum += config->overcurrent_protection;
    checksum += config->motor_direction;
    checksum += config->auto_restart_enable;
    checksum += config->auto_restart_delay_ms;
    checksum += config->max_restart_attempts;
    checksum += config->motor_control_mode;
    
    /* PID parameters */
    checksum = checksum_add_float(checksum, config->pid_target_speed_percent);
    checksum = checksum_add_float(checksum, config->motor_max_rpm);
    checksum = checksum_add_float(checksum, config->speed_pid_kp);
    checksum = checksum_add_float(checksum, config->speed_pid_ki);
    checksum = checksum_add_float(checksum, config->speed_pid_kd);
    checksum = checksum_add_float(checksum, config->pid_target_revolutions);
    checksum = checksum_add_float(checksum, config->pos_pid_kp);
    checksum = checksum_add_float(checksum, config->pos_pid_ki);
    checksum = checksum_add_float(checksum, config->pos_pid_kd);
    
    return checksum;
}

/**
 * @brief Validate motor configuration data integrity
 * 
 * @param config Pointer to motor configuration structure to validate
 * @return uint8_t 1 if valid, 0 if invalid
 */
static uint8_t motor_config_validate(const Motor_Config_t *config)
{
    /* Magic number and parameter ranges share one rule set with the UI commit path */
    if (!motor_config_values_valid(config)) {
        return 0;
    }

    /* Validate checksum */
    uint16_t calculated_checksum = motor_config_calculate_checksum(config);
    if (config->checksum != calculated_checksum) {
        SEGGER_RTT_printf(0, "  ✗ Checksum mismatch: stored=0x%04X, calculated=0x%04X\r\n", 
                         config->checksum, calculated_checksum);
        SEGGER_RTT_printf(0, "  Note: This may be due to checksum algorithm update\r\n");
        return 0;
    }
    
    return 1;
}

/**
 * @brief Load motor configuration from SPI Flash
 * 
 * @details This function attempts to read motor configuration from flash memory.
 *          If no valid configuration is found, it loads default values.
 * 
 * @return uint8_t 1 if config loaded from flash, 0 if defaults were used
 */
uint8_t motor_config_load_from_flash(void)
{
    Motor_Config_t temp_config;
    
    SEGGER_RTT_printf(0, "=== Loading motor config from flash ===\r\n");
    SEGGER_RTT_printf(0, "  Reading from address: 0x%08X, size: %d bytes\r\n", 
                     MOTOR_CONFIG_FLASH_ADDRESS, sizeof(Motor_Config_t));
    
    /* Read configuration from flash */
    DriverStatus flash_status = w25q128_read_data(
        &flash_config, MOTOR_CONFIG_FLASH_ADDRESS,
        (uint8_t *)&temp_config, sizeof(Motor_Config_t));
    if (flash_status != DRIVER_STATUS_OK) {
        SEGGER_RTT_printf(0, "  Flash read failed, status=%d\r\n", flash_status);
        motor_config = default_motor_config;
        motor_config.checksum = motor_config_calculate_checksum(&motor_config);
        return 0;
    }
    
    SEGGER_RTT_printf(0, "  Raw data read - Magic: 0x%08X, Checksum: 0x%04X\r\n",
                     temp_config.magic_number, temp_config.checksum);
    
    /* Validate the loaded configuration */
    if (motor_config_validate(&temp_config)) {
        /* Valid configuration found, use it */
        motor_config = temp_config;
        
        const char* source_str = (motor_config.output_source == 0) ? "Disabled" :
                                (motor_config.output_source == 1) ? "STM32" : "FPGA";
        const char* control_mode_str = control_mode_name(motor_config.motor_control_mode);
        
        SEGGER_RTT_printf(0, "  ✓ Valid config loaded from flash\r\n");
        SEGGER_RTT_printf(0, "  PWM: Freq=%.1fHz, Duty=%.1f%%\r\n", 
                         motor_config.pwm_frequency, motor_config.pwm_duty_cycle);
        SEGGER_RTT_printf(0, "  Source=%s (%d), Direction=%s, Protection=%s\r\n",
                         source_str, motor_config.output_source,
                         motor_config.motor_direction ? "CCW" : "CW",
                         motor_config.overcurrent_protection ? "ON" : "OFF");
        SEGGER_RTT_printf(0, "  Control Mode=%s, Target Speed=%.1f%%, Max RPM=%.0f\r\n",
                         control_mode_str, motor_config.pid_target_speed_percent, motor_config.motor_max_rpm);
        
        SEGGER_RTT_printf(0, "=== Flash config load: SUCCESS ===\r\n");
        return 1;
    } else {
        /* No valid configuration, use defaults and save them */
        SEGGER_RTT_printf(0, "  ✗ Invalid config data - validation failed\r\n");
        if (temp_config.magic_number != MOTOR_CONFIG_MAGIC_NUMBER) {
            SEGGER_RTT_printf(0, "    Expected Magic: 0x%04X, Got: 0x%04X\r\n", 
                             MOTOR_CONFIG_MAGIC_NUMBER, temp_config.magic_number);
        }
        
        motor_config = default_motor_config;
        motor_config.checksum = motor_config_calculate_checksum(&motor_config);
        
        SEGGER_RTT_printf(0, "  Using defaults: Freq=%.1fHz, Duty=%.1f%%, Source=%d\r\n",
                         motor_config.pwm_frequency, motor_config.pwm_duty_cycle, motor_config.output_source);
        
        /* Save default configuration to flash with new checksum algorithm */
        SEGGER_RTT_printf(0, "  Saving default config with updated checksum algorithm...\r\n");
        motor_config_save_to_flash();
        
        SEGGER_RTT_printf(0, "=== Flash config load: DEFAULTS USED ===\r\n");
        return 0;
    }
}

/**
 * @brief Save current motor configuration to SPI Flash
 * 
 * @details This function saves the current motor configuration to flash memory
 *          for persistence across system restarts.
 * 
 * @return uint8_t 1 if successful, 0 if failed
 */
uint8_t motor_config_save_to_flash(void)
{
    if (flash_available == 0U) {
        SEGGER_RTT_printf(0, "Flash unavailable; configuration was not saved\r\n");
        return 0;
    }

    const char* source_str = (motor_config.output_source == 0) ? "Disabled" :
                            (motor_config.output_source == 1) ? "STM32" : "FPGA";
    const char* control_mode_str = control_mode_name(motor_config.motor_control_mode);
    
    SEGGER_RTT_printf(0, "=== Saving motor config to flash ===\r\n");
    SEGGER_RTT_printf(0, "  PWM: Freq=%.1fHz, Duty=%.1f%%\r\n", 
                     motor_config.pwm_frequency, motor_config.pwm_duty_cycle);
    SEGGER_RTT_printf(0, "  Source=%s (%d), Direction=%s, Protection=%s\r\n",
                     source_str, motor_config.output_source,
                     motor_config.motor_direction ? "CCW" : "CW",
                     motor_config.overcurrent_protection ? "ON" : "OFF");
    SEGGER_RTT_printf(0, "  Control Mode=%s, Target Speed=%.1f%%, Max RPM=%.0f\r\n",
                     control_mode_str, motor_config.pid_target_speed_percent, motor_config.motor_max_rpm);
    SEGGER_RTT_printf(0, "  Magic: 0x%08X, Size: %d bytes\r\n", 
                     motor_config.magic_number, sizeof(Motor_Config_t));
    
    /* Calculate checksum before saving */
    uint16_t old_checksum = motor_config.checksum;
    motor_config.checksum = motor_config_calculate_checksum(&motor_config);
    SEGGER_RTT_printf(0, "  Checksum: 0x%04X (was 0x%04X)\r\n", motor_config.checksum, old_checksum);
    
    /* Erase sector before writing */
    SEGGER_RTT_printf(0, "  Erasing flash sector at 0x%08X...\r\n", MOTOR_CONFIG_FLASH_ADDRESS);
    DriverStatus flash_status = w25q128_sector_erase(
        &flash_config, MOTOR_CONFIG_FLASH_ADDRESS);
    if (flash_status != DRIVER_STATUS_OK) {
        SEGGER_RTT_printf(0, "  Sector erase failed, status=%d\r\n", flash_status);
        return 0;
    }
    SEGGER_RTT_printf(0, "  Sector erase completed\r\n");
    
    /* Write configuration to flash */
    SEGGER_RTT_printf(0, "  Writing %d bytes to flash...\r\n", sizeof(Motor_Config_t));
    flash_status = w25q128_page_program(
        &flash_config, MOTOR_CONFIG_FLASH_ADDRESS,
        (const uint8_t *)&motor_config, sizeof(Motor_Config_t));
    if (flash_status != DRIVER_STATUS_OK) {
        SEGGER_RTT_printf(0, "  Flash write failed, status=%d\r\n", flash_status);
        return 0;
    }
    SEGGER_RTT_printf(0, "  Flash write completed\r\n");
    
    /* Verify the write by reading back */
    Motor_Config_t verify_config;
    flash_status = w25q128_read_data(
        &flash_config, MOTOR_CONFIG_FLASH_ADDRESS,
        (uint8_t *)&verify_config, sizeof(Motor_Config_t));
    if (flash_status != DRIVER_STATUS_OK) {
        SEGGER_RTT_printf(0, "  Verification read failed, status=%d\r\n",
                         flash_status);
        return 0;
    }
    
    if (memcmp(&verify_config, &motor_config, sizeof(Motor_Config_t)) == 0) {
        SEGGER_RTT_printf(0, "  Flash write verification: PASS\r\n");
    } else {
        SEGGER_RTT_printf(0, "  Flash write verification: FAIL (Magic: 0x%08X, Checksum: 0x%04X)\r\n",
                         verify_config.magic_number, verify_config.checksum);
        return 0;
    }
    
    SEGGER_RTT_printf(0, "=== Motor config flash save completed ===\r\n");
    return 1;
}

/**
 * @brief Initialize motor configuration system
 * 
 * @details This function initializes the SPI Flash, UART, and loads motor configuration.
 *          This should be called during system startup after SPI is initialized.
 */
void motor_config_init(void)
{
    uint8_t manufacturer_id;
    uint16_t device_id;
    
    flash_available = 0U;

    /* Initialize UART for FPGA communication */
    (void)motor_uart_init();
    
    /* Initialize motor protection system */
    motor_protection_init();
    
    /* Initialize W25Q128 Flash */
    SEGGER_RTT_printf(0, "Initializing W25Q128 Flash...\r\n");
    DriverStatus flash_status = w25q128_init(&flash_config);
    if (flash_status != DRIVER_STATUS_OK) {
        SEGGER_RTT_printf(0, "Flash initialization failed, status=%d\r\n",
                         flash_status);
        motor_config = default_motor_config;
        motor_config.checksum = motor_config_calculate_checksum(&motor_config);
        return;
    }
    SEGGER_RTT_printf(0, "Flash init completed, reading JEDEC ID...\r\n");
    
    /* Verify flash connection */
    flash_status = w25q128_read_jedec_id(&flash_config, &manufacturer_id,
                                         &device_id);
    if (flash_status == DRIVER_STATUS_OK) {
        if (manufacturer_id == W25Q128_JEDEC_MANUFACTURER_ID && 
            device_id == W25Q128_JEDEC_DEVICE_ID) {
            SEGGER_RTT_printf(0, "W25Q128 Flash detected successfully\r\n");
            flash_available = 1U;
            
            /* Load motor configuration from flash */
            motor_config_load_from_flash();
        } else {
            SEGGER_RTT_printf(0, "Flash ID mismatch: 0x%02X:0x%04X\r\n", 
                             manufacturer_id, device_id);
            /* Use default configuration */
            motor_config = default_motor_config;
            motor_config.checksum = motor_config_calculate_checksum(&motor_config);
        }
    } else {
        SEGGER_RTT_printf(0, "Failed to read Flash JEDEC ID\r\n");
        /* Use default configuration */
        motor_config = default_motor_config;
        motor_config.checksum = motor_config_calculate_checksum(&motor_config);
    }
    
    /* UI synchronization will be done after UI system is initialized */
    SEGGER_RTT_printf(0, "Motor configuration loaded, UI sync deferred until UI init\r\n");
}
