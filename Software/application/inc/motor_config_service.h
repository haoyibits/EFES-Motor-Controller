/**
 ******************************************************************************
 * @file           : motor_config_service.h
 * @brief          : Transactional motor configuration editing
 ******************************************************************************
 * @details
 * Wraps `motor_config` (in `motor.h`) with a begin/draft/commit/cancel
 * transaction so UI code can stage edits to a private copy, validate them,
 * and only publish to the live configuration (and flash) on commit. Used by
 * `motor_ui_model.c`, the only caller of this service.
 ******************************************************************************
 */

#ifndef MOTOR_CONFIG_SERVICE_H
#define MOTOR_CONFIG_SERVICE_H

#include <stdbool.h>

#include "motor.h"

/** @brief Draft configuration plus whether a transaction is currently open. */
typedef struct {
    Motor_Config_t draft;
    bool active;
} Motor_Config_Transaction_t;

/**
 * @brief Open a transaction, seeding the draft from the live configuration.
 * @param transaction Transaction to open.
 */
void motor_config_transaction_begin(Motor_Config_Transaction_t *transaction);

/**
 * @brief Get a writable pointer to the transaction's draft configuration.
 * @param transaction Transaction to query.
 * @return Pointer to the draft, or NULL if @p transaction is NULL or not active.
 */
Motor_Config_t *motor_config_transaction_draft(Motor_Config_Transaction_t *transaction);

/**
 * @brief Validate and publish the draft to the live configuration and flash.
 * @param transaction Transaction to commit.
 * @param apply_immediately If true, also apply the new config to the motor
 *                          driver right away (motor_apply_config()).
 * @return true if the draft was valid and successfully saved, false otherwise.
 */
bool motor_config_transaction_commit(Motor_Config_Transaction_t *transaction,
                                     bool apply_immediately);

/**
 * @brief Discard the draft without touching the live configuration.
 * @param transaction Transaction to cancel.
 */
void motor_config_transaction_cancel(Motor_Config_Transaction_t *transaction);

/**
 * @brief Check whether a configuration's fields are all within valid ranges.
 * @param config Configuration to validate.
 * @return true if @p config is non-NULL and every field is in range, false otherwise.
 */
bool motor_config_values_valid(const Motor_Config_t *config);

#endif /* MOTOR_CONFIG_SERVICE_H */
