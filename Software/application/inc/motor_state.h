/**
 ******************************************************************************
 * @file           : motor_state.h
 * @brief          : Pure motor runtime state transitions
 ******************************************************************************
 * @details
 * Small state machine tracking whether the motor is stopped, in its startup
 * grace period, or running, plus the overcurrent threshold that applies in
 * each phase (a higher inrush-tolerant threshold while starting). Contains
 * no hardware access — callers (e.g. `motor.c`) own reading the current
 * sensor and calling these transitions, which keeps this module unit-testable
 * off-target.
 ******************************************************************************
 */

#ifndef MOTOR_STATE_H
#define MOTOR_STATE_H

#include <stdint.h>

/** @brief Motor runtime state. */
typedef enum {
    MOTOR_STATE_STOPPED = 0,
    MOTOR_STATE_STARTING,
    MOTOR_STATE_RUNNING
} Motor_State_t;

/** @brief Motor state plus the bookkeeping needed for overcurrent monitoring. */
typedef struct {
    Motor_State_t state;
    uint32_t startup_start_time;
    uint8_t overcurrent_count;
    uint16_t current_threshold;
} Motor_Current_Monitor_t;

/**
 * @brief Initialize a monitor to the stopped state.
 * @param monitor Monitor to initialize.
 * @param running_threshold Overcurrent threshold to use once running.
 */
void motor_state_init(Motor_Current_Monitor_t *monitor, uint16_t running_threshold);

/**
 * @brief Transition to the starting state and begin the startup timeout.
 * @param monitor Monitor to update.
 * @param now_ms Current timestamp in milliseconds.
 * @param startup_threshold Relaxed overcurrent threshold used during startup.
 */
void motor_state_start(Motor_Current_Monitor_t *monitor,
                       uint32_t now_ms,
                       uint16_t startup_threshold);

/**
 * @brief Transition to the stopped state.
 * @param monitor Monitor to update.
 * @param running_threshold Threshold restored for the next run, once started again.
 */
void motor_state_stop(Motor_Current_Monitor_t *monitor, uint16_t running_threshold);

/**
 * @brief Advance the state machine (call periodically from the main loop).
 *
 * @details While starting, promotes to running once @p startup_timeout_ms
 *          has elapsed since motor_state_start(), switching the threshold
 *          back to @p running_threshold. No-op while stopped or running.
 *
 * @param monitor Monitor to update.
 * @param now_ms Current timestamp in milliseconds.
 * @param startup_timeout_ms Duration of the startup grace period.
 * @param running_threshold Overcurrent threshold to apply once running.
 */
void motor_state_update(Motor_Current_Monitor_t *monitor,
                        uint32_t now_ms,
                        uint32_t startup_timeout_ms,
                        uint16_t running_threshold);

#endif /* MOTOR_STATE_H */
