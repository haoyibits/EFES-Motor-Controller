/**
 ******************************************************************************
 * @file           : motor_config_service.c
 * @brief          : Transactional motor configuration editing
 ******************************************************************************
 */

#include "motor_config_service.h"

#include <stddef.h>

/**
 * @brief Check whether a configuration's fields are all within valid ranges.
 *
 * @details Rejects a NULL pointer, a mismatched magic number (e.g. an
 *          uninitialized/corrupt struct), and any field outside the range
 *          the motor driver and UI widgets are designed for. Called by
 *          motor_config_transaction_commit() before publishing a draft.
 *
 * @param config Configuration to validate.
 * @return true if @p config is non-NULL and every field is in range, false otherwise.
 */
bool motor_config_values_valid(const Motor_Config_t *config)
{
    if (config == NULL ||
        config->magic_number != MOTOR_CONFIG_MAGIC_NUMBER ||
        config->pwm_frequency < 100.0f || config->pwm_frequency > 50000.0f ||
        config->pwm_duty_cycle < 0.0f || config->pwm_duty_cycle > 100.0f ||
        config->output_source > 2U ||
        config->overcurrent_protection > 1U ||
        config->motor_direction > 1U ||
        config->auto_restart_enable > 1U ||
        config->auto_restart_delay_ms < 1000U || config->auto_restart_delay_ms > 60000U ||
        config->max_restart_attempts < 1U || config->max_restart_attempts > 10U ||
        config->motor_control_mode > MOTOR_CONTROL_MODE_PID_POSITION ||
        config->pid_target_speed_percent < 0.0f || config->pid_target_speed_percent > 100.0f ||
        config->motor_max_rpm < 100.0f || config->motor_max_rpm > 50000.0f ||
        config->speed_pid_kp < 0.0f || config->speed_pid_kp > 1000.0f ||
        config->speed_pid_ki < 0.0f || config->speed_pid_ki > 1000.0f ||
        config->speed_pid_kd < 0.0f || config->speed_pid_kd > 1000.0f ||
        config->pid_target_revolutions < 0.0f || config->pid_target_revolutions > 1000.0f ||
        config->pos_pid_kp < 0.0f || config->pos_pid_kp > 1000.0f ||
        config->pos_pid_ki < 0.0f || config->pos_pid_ki > 1000.0f ||
        config->pos_pid_kd < 0.0f || config->pos_pid_kd > 1000.0f) {
        return false;
    }

    return true;
}

/**
 * @brief Open a transaction, seeding the draft from the live configuration.
 * @param transaction Transaction to open.
 */
void motor_config_transaction_begin(Motor_Config_Transaction_t *transaction)
{
    if (transaction == NULL) {
        return;
    }

    transaction->draft = motor_config;
    transaction->active = true;
}

/**
 * @brief Get a writable pointer to the transaction's draft configuration.
 * @param transaction Transaction to query.
 * @return Pointer to the draft, or NULL if @p transaction is NULL or not active.
 */
Motor_Config_t *motor_config_transaction_draft(Motor_Config_Transaction_t *transaction)
{
    if (transaction == NULL || !transaction->active) {
        return NULL;
    }

    return &transaction->draft;
}

/**
 * @brief Validate and publish the draft to the live configuration and flash.
 *
 * @details Rejects the commit (leaving `motor_config` untouched) when no
 *          transaction is open or the draft fails validation. On success the
 *          transaction is closed, the draft becomes the new `motor_config`,
 *          and it is persisted to flash; a save failure is still reported as
 *          a failed commit even though `motor_config` was already updated.
 *
 * @param transaction Transaction to commit.
 * @param apply_immediately If true, also apply the new config to the motor
 *                          driver right away (motor_apply_config()).
 * @return true if the draft was valid and successfully saved, false otherwise.
 */
bool motor_config_transaction_commit(Motor_Config_Transaction_t *transaction,
                                     bool apply_immediately)
{
    if (transaction == NULL || !transaction->active ||
        !motor_config_values_valid(&transaction->draft)) {
        return false;
    }

    motor_config = transaction->draft;
    transaction->active = false;

    if (!motor_config_save_to_flash()) {
        return false;
    }

    if (apply_immediately) {
        motor_apply_config();
    }

    return true;
}

/**
 * @brief Discard the draft without touching the live configuration.
 * @param transaction Transaction to cancel.
 */
void motor_config_transaction_cancel(Motor_Config_Transaction_t *transaction)
{
    if (transaction == NULL) {
        return;
    }

    transaction->active = false;
}
