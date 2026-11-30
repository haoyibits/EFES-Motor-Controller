/**
 ******************************************************************************
 * @file           : pid_controller.h
 * @brief          : Hardware-independent positional PID controller
 ******************************************************************************
 * @details
 * Implements the positional PID control law:
 *   PID_OUT = (Kp * error) + (Ki * integral) + (Kd * derivative)
 * where:
 *   - error      = target - measured
 *   - integral   = cumulative sum of error (clamped for anti-windup)
 *   - derivative = error - prev_error
 ******************************************************************************
 */

#ifndef PID_CONTROLLER_H
#define PID_CONTROLLER_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Number of historical PID samples kept for OLED curve plotting. */
#define PID_TRACE_CAPACITY 64U

/** @brief Single telemetry sample captured on each PID update step. */
typedef struct {
    float target;   /**< Target setpoint (RPM or revolutions) */
    float measured; /**< Measured feedback (RPM or revolutions) */
    float output;   /**< Controller output (% duty, signed for position) */
} PID_Trace_Sample_t;

/** @brief Fixed-size ring buffer of recent PID telemetry samples. */
typedef struct {
    PID_Trace_Sample_t samples[PID_TRACE_CAPACITY];
    uint16_t head;  /**< Next write index */
    uint16_t count; /**< Valid sample count (0..PID_TRACE_CAPACITY) */
} PID_Trace_t;

/** @brief Positional PID controller state and parameters. */
typedef struct {
    float kp;            /**< Proportional gain */
    float ki;            /**< Integral gain */
    float kd;            /**< Derivative gain */
    float output_min;    /**< Lower output saturation limit */
    float output_max;    /**< Upper output saturation limit */
    float integral_min;  /**< Lower integral anti-windup limit */
    float integral_max;  /**< Upper integral anti-windup limit */
    float deadband;      /**< Error deadband (0 to disable) */
    float integral;      /**< Cumulative error */
    float prev_error;    /**< Previous error sample */
    bool has_prev_error; /**< True after at least one compute step since reset */
} PID_Controller_t;

/**
 * @brief Initialize a PID controller with gains and output limits.
 *
 * @details Sets integral limits equal to output limits by default and resets
 *          internal state. Call pid_controller_set_integral_limits() or
 *          pid_controller_set_deadband() to customize further.
 *
 * @param pid Controller instance to initialize.
 * @param kp Proportional gain.
 * @param ki Integral gain.
 * @param kd Derivative gain.
 * @param output_min Minimum output value.
 * @param output_max Maximum output value.
 */
void pid_controller_init(PID_Controller_t *pid,
                         float kp,
                         float ki,
                         float kd,
                         float output_min,
                         float output_max);

/**
 * @brief Update PID gains without resetting accumulated state.
 * @param pid Controller instance.
 * @param kp Proportional gain.
 * @param ki Integral gain.
 * @param kd Derivative gain.
 */
void pid_controller_set_gains(PID_Controller_t *pid, float kp, float ki, float kd);

/**
 * @brief Set anti-windup limits on the accumulated integral error.
 * @param pid Controller instance.
 * @param integral_min Minimum integral value.
 * @param integral_max Maximum integral value.
 */
void pid_controller_set_integral_limits(PID_Controller_t *pid,
                                        float integral_min,
                                        float integral_max);

/**
 * @brief Set the error deadband around the target.
 * @details When deadband > 0 and |error| <= deadband, compute() returns 0.0f
 *          and pauses integral accumulation.
 * @param pid Controller instance.
 * @param deadband Non-negative deadband threshold.
 */
void pid_controller_set_deadband(PID_Controller_t *pid, float deadband);

/**
 * @brief Reset accumulated integral and previous error state.
 * @param pid Controller instance.
 */
void pid_controller_reset(PID_Controller_t *pid);

/**
 * @brief Run one PID control step.
 *
 * @param pid Controller instance.
 * @param target Desired setpoint.
 * @param measured Current measured feedback value.
 * @return Saturated control output in [output_min, output_max].
 */
float pid_controller_compute(PID_Controller_t *pid, float target, float measured);

/**
 * @brief Clear all recorded PID trace samples.
 * @param trace Trace buffer to reset.
 */
void pid_trace_reset(PID_Trace_t *trace);

/**
 * @brief Append one PID telemetry sample to the ring buffer.
 * @param trace Trace buffer.
 * @param target Current setpoint.
 * @param measured Current feedback measurement.
 * @param output Current PID output.
 */
void pid_trace_push(PID_Trace_t *trace, float target, float measured, float output);

/**
 * @brief Return the number of valid samples currently stored.
 * @param trace Trace buffer.
 * @return Sample count in [0, PID_TRACE_CAPACITY].
 */
uint16_t pid_trace_count(const PID_Trace_t *trace);

/**
 * @brief Read a sample ordered from oldest (index 0) to newest (count - 1).
 * @param trace Trace buffer.
 * @param index Sample index from oldest.
 * @param out Output sample pointer.
 * @return true if @p index was valid and @p out was populated.
 */
bool pid_trace_get(const PID_Trace_t *trace, uint16_t index, PID_Trace_Sample_t *out);

/**
 * @brief Read the most recently pushed sample.
 * @param trace Trace buffer.
 * @param out Output sample pointer.
 * @return true if the trace is non-empty and @p out was populated.
 */
bool pid_trace_latest(const PID_Trace_t *trace, PID_Trace_Sample_t *out);

/**
 * @brief Compute padded Y-axis bounds covering all target and measured values.
 *
 * @param trace Trace buffer.
 * @param min_span Minimum Y-axis span to keep flat traces readable.
 * @param out_min Lower Y bound output.
 * @param out_max Upper Y bound output.
 */
void pid_trace_compute_bounds(const PID_Trace_t *trace,
                              float min_span,
                              float *out_min,
                              float *out_max);

#endif /* PID_CONTROLLER_H */
