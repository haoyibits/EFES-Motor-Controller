/**
 ******************************************************************************
 * @file           : motor_ui_model.c
 * @author         : Haoyi Chen
 * @brief          : Motor UI view model and application actions
 ******************************************************************************
 * @details
 * This file maps the persisted motor configuration (`motor_config`) to the
 * plain-data view model (`motor_ui_model`) consumed by the OLED menu, and
 * drives the transactional edit flow used by the menu windows: begin/confirm/
 * cancel edit a single field at a time through a `Motor_Config_Transaction_t`,
 * while the boolean-toggle and radio-button setters commit immediately.
 * This is also the only application file allowed to call into `ui_menu.h`;
 * `motor_ui_notify_*` wraps the popups so the rest of the application never
 * touches UI internals directly.
 ******************************************************************************
 */

#include "motor_ui_model.h"

#include "motor.h"
#include "motor_config_service.h"
#include "ui_menu.h"

#include <stddef.h>

/** @brief View model bound to the OLED menu widgets. */
Motor_UI_Model_t motor_ui_model;

/** @brief Draft/commit transaction shared by all edit-flow entry points. */
static Motor_Config_Transaction_t config_transaction;
/** @brief Field currently being edited via motor_ui_begin_edit(), if any. */
static Motor_UI_Field_t active_field = MOTOR_UI_FIELD_NONE;

/**
 * @brief Refresh the UI view model from the live motor configuration.
 *
 * @details Converts stored units (e.g. Hz) to display units (e.g. kHz) and
 *          normalizes flag bytes to bool. Called after config load and after
 *          every commit/cancel so the menu always reflects committed state.
 */
void motor_ui_update_from_config(void)
{
    motor_ui_model.pwm_frequency_khz = motor_config.pwm_frequency / 1000.0f;
    motor_ui_model.pwm_duty_percent = motor_config.pwm_duty_cycle;
    motor_ui_model.pid_target_speed_percent = motor_config.pid_target_speed_percent;
    motor_ui_model.speed_pid_kp = motor_config.speed_pid_kp;
    motor_ui_model.speed_pid_ki = motor_config.speed_pid_ki;
    motor_ui_model.speed_pid_kd = motor_config.speed_pid_kd;
    motor_ui_model.pid_target_revolutions = motor_config.pid_target_revolutions;
    motor_ui_model.pos_pid_kp = motor_config.pos_pid_kp;
    motor_ui_model.pos_pid_ki = motor_config.pos_pid_ki;
    motor_ui_model.pos_pid_kd = motor_config.pos_pid_kd;
    motor_ui_model.restart_delay_ms = motor_config.auto_restart_delay_ms;
    motor_ui_model.max_restart_attempts = motor_config.max_restart_attempts;
    motor_ui_model.overcurrent_protection = motor_config.overcurrent_protection != 0U;
    motor_ui_model.auto_restart = motor_config.auto_restart_enable != 0U;
}

/**
 * @brief Notify the UI layer that motor protection tripped on overcurrent.
 * @note This is the only place outside `Drivers/OLED_UI_Core` allowed to
 *       know which popup a protection event maps to; callers (e.g. the
 *       application event dispatcher) never include OLED UI headers.
 */
void motor_ui_notify_overcurrent_fault(void)
{
    ShowOvercurrentFaultPopup();
}

/** @brief Notify the UI layer that the motor is auto-restarting. */
void motor_ui_notify_restarting(void)
{
    ShowMotorRestartPopup();
}

/** @brief Notify the UI layer that the maximum restart attempts was reached. */
void motor_ui_notify_max_restarts_reached(void)
{
    ShowMaxAttemptsReachedPopup();
}

/**
 * @brief Begin an editing session for a single config field.
 *
 * @details Opens a config transaction and records which field the pending
 *          edit applies to; the view model is refreshed so the menu widget
 *          starts from the currently committed value.
 *
 * @param field Field the UI is about to let the user edit.
 */
void motor_ui_begin_edit(Motor_UI_Field_t field)
{
    motor_config_transaction_begin(&config_transaction);
    active_field = field;
    motor_ui_update_from_config();
}

/**
 * @brief Apply the value edited in the view model and commit the transaction.
 *
 * @details Writes `motor_ui_model` back into the transaction draft for
 *          whichever field was passed to motor_ui_begin_edit(), then commits.
 *          If no transaction is open, or no field was selected, the
 *          transaction is cancelled instead and the call reports failure.
 *
 * @return true if the edit was committed, false if cancelled/rejected.
 */
bool motor_ui_confirm_edit(void)
{
    Motor_Config_t *draft = motor_config_transaction_draft(&config_transaction);
    if (draft == NULL) {
        return false;
    }

    bool apply_immediately = false;

    switch (active_field) {
        case MOTOR_UI_FIELD_PWM_FREQUENCY:
            draft->pwm_frequency = motor_ui_model.pwm_frequency_khz * 1000.0f;
            break;
        case MOTOR_UI_FIELD_PWM_DUTY:
            draft->pwm_duty_cycle = motor_ui_model.pwm_duty_percent;
            break;
        case MOTOR_UI_FIELD_RESTART_DELAY:
            draft->auto_restart_delay_ms = (uint16_t)motor_ui_model.restart_delay_ms;
            break;
        case MOTOR_UI_FIELD_MAX_RESTART_ATTEMPTS:
            draft->max_restart_attempts = (uint8_t)motor_ui_model.max_restart_attempts;
            break;
        case MOTOR_UI_FIELD_PID_TARGET_SPEED:
            draft->pid_target_speed_percent = motor_ui_model.pid_target_speed_percent;
            break;
        case MOTOR_UI_FIELD_SPEED_PID_KP:
            draft->speed_pid_kp = motor_ui_model.speed_pid_kp;
            break;
        case MOTOR_UI_FIELD_SPEED_PID_KI:
            draft->speed_pid_ki = motor_ui_model.speed_pid_ki;
            break;
        case MOTOR_UI_FIELD_SPEED_PID_KD:
            draft->speed_pid_kd = motor_ui_model.speed_pid_kd;
            break;
        case MOTOR_UI_FIELD_PID_TARGET_REVS:
            draft->pid_target_revolutions = motor_ui_model.pid_target_revolutions;
            apply_immediately = (draft->output_source > 0U) &&
                                (draft->motor_control_mode == MOTOR_CONTROL_MODE_PID_POSITION);
            break;
        case MOTOR_UI_FIELD_POS_PID_KP:
            draft->pos_pid_kp = motor_ui_model.pos_pid_kp;
            break;
        case MOTOR_UI_FIELD_POS_PID_KI:
            draft->pos_pid_ki = motor_ui_model.pos_pid_ki;
            break;
        case MOTOR_UI_FIELD_POS_PID_KD:
            draft->pos_pid_kd = motor_ui_model.pos_pid_kd;
            break;
        case MOTOR_UI_FIELD_NONE:
        default:
            motor_config_transaction_cancel(&config_transaction);
            return false;
    }

    const bool committed = motor_config_transaction_commit(&config_transaction, apply_immediately);
    active_field = MOTOR_UI_FIELD_NONE;
    motor_ui_update_from_config();
    return committed;
}

/**
 * @brief Discard the in-progress edit and restore the view model.
 *
 * @details Rolls back the open transaction (if any) and re-syncs the view
 *          model from the still-committed configuration, so the menu shows
 *          the pre-edit value.
 */
void motor_ui_cancel_edit(void)
{
    motor_config_transaction_cancel(&config_transaction);
    active_field = MOTOR_UI_FIELD_NONE;
    motor_ui_update_from_config();
}

/**
 * @brief Commit the overcurrent-protection and auto-restart toggle switches.
 *
 * @details Unlike motor_ui_begin_edit()/motor_ui_confirm_edit(), the
 *          protection toggles apply directly to the view model as the user
 *          flips them, so this opens and commits a transaction in one call.
 *
 * @return true if the transaction was committed, false otherwise.
 */
bool motor_ui_commit_protection(void)
{
    motor_config_transaction_begin(&config_transaction);
    Motor_Config_t *draft = motor_config_transaction_draft(&config_transaction);
    draft->overcurrent_protection = motor_ui_model.overcurrent_protection ? 1U : 0U;
    draft->auto_restart_enable = motor_ui_model.auto_restart ? 1U : 0U;
    return motor_config_transaction_commit(&config_transaction, false);
}

/**
 * @brief Set the PWM output source (e.g. internal PID vs. external FPGA) and commit.
 *
 * @param output_source New output source selector value.
 * @return true if the transaction was committed, false otherwise.
 */
bool motor_ui_set_output_source(uint8_t output_source)
{
    motor_config_transaction_begin(&config_transaction);
    motor_config_transaction_draft(&config_transaction)->output_source = output_source;
    const bool committed = motor_config_transaction_commit(&config_transaction, true);
    motor_ui_update_from_config();
    return committed;
}

/**
 * @brief Set the motor rotation direction and commit.
 *
 * @param direction New direction selector value (e.g. CW/CCW).
 * @return true if the transaction was committed, false otherwise.
 */
bool motor_ui_set_direction(uint8_t direction)
{
    motor_config_transaction_begin(&config_transaction);
    motor_config_transaction_draft(&config_transaction)->motor_direction = direction;
    const bool committed = motor_config_transaction_commit(&config_transaction, false);
    motor_ui_update_from_config();
    return committed;
}

/**
 * @brief Set the motor control mode (e.g. open-loop vs. PID) and commit.
 *
 * @details No-op fast path when the requested mode already matches the
 *          committed configuration, avoiding an unnecessary transaction.
 *
 * @param control_mode New control mode selector value.
 * @return true if already set or the transaction was committed, false otherwise.
 */
bool motor_ui_set_control_mode(uint8_t control_mode)
{
    if (motor_config.motor_control_mode == control_mode) {
        return true;
    }

    motor_config_transaction_begin(&config_transaction);
    motor_config_transaction_draft(&config_transaction)->motor_control_mode = control_mode;
    const bool committed = motor_config_transaction_commit(&config_transaction, false);
    motor_ui_update_from_config();
    return committed;
}
