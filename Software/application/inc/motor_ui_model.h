/**
 ******************************************************************************
 * @file           : motor_ui_model.h
 * @brief          : Motor UI view model and application actions
 ******************************************************************************
 */

#ifndef MOTOR_UI_MODEL_H
#define MOTOR_UI_MODEL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float pwm_frequency_khz;
    float pwm_duty_percent;
    float pid_target_speed_percent;
    float speed_pid_kp;
    float speed_pid_ki;
    float speed_pid_kd;
    float pid_target_revolutions;
    float pos_pid_kp;
    float pos_pid_ki;
    float pos_pid_kd;
    int32_t restart_delay_ms;
    int32_t max_restart_attempts;
    bool overcurrent_protection;
    bool auto_restart;
} Motor_UI_Model_t;

typedef enum {
    MOTOR_UI_FIELD_NONE = 0,
    MOTOR_UI_FIELD_PWM_FREQUENCY,
    MOTOR_UI_FIELD_PWM_DUTY,
    MOTOR_UI_FIELD_RESTART_DELAY,
    MOTOR_UI_FIELD_MAX_RESTART_ATTEMPTS,
    MOTOR_UI_FIELD_PID_TARGET_SPEED,
    MOTOR_UI_FIELD_SPEED_PID_KP,
    MOTOR_UI_FIELD_SPEED_PID_KI,
    MOTOR_UI_FIELD_SPEED_PID_KD,
    MOTOR_UI_FIELD_PID_TARGET_REVS,
    MOTOR_UI_FIELD_POS_PID_KP,
    MOTOR_UI_FIELD_POS_PID_KI,
    MOTOR_UI_FIELD_POS_PID_KD
} Motor_UI_Field_t;

extern Motor_UI_Model_t motor_ui_model;

void motor_ui_update_from_config(void);

/**
 * @brief Notify the UI layer that motor protection tripped on overcurrent.
 * @note This is the only place outside `Drivers/OLED_UI_Core` allowed to
 *       know which popup a protection event maps to; callers (e.g. the
 *       application event dispatcher) never include OLED UI headers.
 */
void motor_ui_notify_overcurrent_fault(void);

/** @brief Notify the UI layer that the motor is auto-restarting. */
void motor_ui_notify_restarting(void);

/** @brief Notify the UI layer that the maximum restart attempts was reached. */
void motor_ui_notify_max_restarts_reached(void);

void motor_ui_begin_edit(Motor_UI_Field_t field);
bool motor_ui_confirm_edit(void);
void motor_ui_cancel_edit(void);
bool motor_ui_commit_protection(void);
bool motor_ui_set_output_source(uint8_t output_source);
bool motor_ui_set_direction(uint8_t direction);
bool motor_ui_set_control_mode(uint8_t control_mode);

#endif /* MOTOR_UI_MODEL_H */
