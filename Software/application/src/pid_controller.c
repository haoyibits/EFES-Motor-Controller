/**
 ******************************************************************************
 * @file           : pid_controller.c
 * @brief          : Hardware-independent positional PID controller
 ******************************************************************************
 */

#include "pid_controller.h"

#include <math.h>
#include <stddef.h>

static float clamp_float(float value, float min_val, float max_val)
{
    if (value < min_val) {
        return min_val;
    }
    if (value > max_val) {
        return max_val;
    }
    return value;
}

void pid_controller_init(PID_Controller_t *pid,
                         float kp,
                         float ki,
                         float kd,
                         float output_min,
                         float output_max)
{
    if (pid == NULL) {
        return;
    }

    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    pid->output_min = output_min;
    pid->output_max = output_max;
    pid->integral_min = output_min;
    pid->integral_max = output_max;
    pid->deadband = 0.0f;
    pid_controller_reset(pid);
}

void pid_controller_set_gains(PID_Controller_t *pid, float kp, float ki, float kd)
{
    if (pid == NULL) {
        return;
    }

    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
}

void pid_controller_set_integral_limits(PID_Controller_t *pid,
                                        float integral_min,
                                        float integral_max)
{
    if (pid == NULL) {
        return;
    }

    pid->integral_min = integral_min;
    pid->integral_max = integral_max;
    pid->integral = clamp_float(pid->integral, integral_min, integral_max);
}

void pid_controller_set_deadband(PID_Controller_t *pid, float deadband)
{
    if (pid == NULL) {
        return;
    }

    pid->deadband = (deadband > 0.0f) ? deadband : 0.0f;
}

void pid_controller_reset(PID_Controller_t *pid)
{
    if (pid == NULL) {
        return;
    }

    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
    pid->has_prev_error = false;
}

float pid_controller_compute(PID_Controller_t *pid, float target, float measured)
{
    if (pid == NULL) {
        return 0.0f;
    }

    const float error = target - measured;

    if ((pid->deadband > 0.0f) && (fabsf(error) <= pid->deadband)) {
        pid->prev_error = error;
        pid->has_prev_error = true;
        return 0.0f;
    }

    pid->integral = clamp_float(pid->integral + error,
                                pid->integral_min,
                                pid->integral_max);

    const float derivative = pid->has_prev_error ? (error - pid->prev_error) : 0.0f;
    pid->prev_error = error;
    pid->has_prev_error = true;

    const float output = (pid->kp * error) +
                         (pid->ki * pid->integral) +
                         (pid->kd * derivative);

    return clamp_float(output, pid->output_min, pid->output_max);
}

void pid_trace_reset(PID_Trace_t *trace)
{
    if (trace == NULL) {
        return;
    }

    trace->head = 0U;
    trace->count = 0U;
}

void pid_trace_push(PID_Trace_t *trace, float target, float measured, float output)
{
    if (trace == NULL) {
        return;
    }

    trace->samples[trace->head].target = target;
    trace->samples[trace->head].measured = measured;
    trace->samples[trace->head].output = output;

    trace->head = (uint16_t)((trace->head + 1U) % PID_TRACE_CAPACITY);
    if (trace->count < PID_TRACE_CAPACITY) {
        trace->count++;
    }
}

uint16_t pid_trace_count(const PID_Trace_t *trace)
{
    if (trace == NULL) {
        return 0U;
    }

    return trace->count;
}

bool pid_trace_get(const PID_Trace_t *trace, uint16_t index, PID_Trace_Sample_t *out)
{
    if ((trace == NULL) || (out == NULL) || (index >= trace->count)) {
        return false;
    }

    const uint16_t oldest = (trace->count == PID_TRACE_CAPACITY) ? trace->head : 0U;
    const uint16_t slot = (uint16_t)((oldest + index) % PID_TRACE_CAPACITY);
    *out = trace->samples[slot];
    return true;
}

bool pid_trace_latest(const PID_Trace_t *trace, PID_Trace_Sample_t *out)
{
    if ((trace == NULL) || (out == NULL) || (trace->count == 0U)) {
        return false;
    }

    return pid_trace_get(trace, (uint16_t)(trace->count - 1U), out);
}

void pid_trace_compute_bounds(const PID_Trace_t *trace,
                              float min_span,
                              float *out_min,
                              float *out_max)
{
    if ((out_min == NULL) || (out_max == NULL)) {
        return;
    }

    const float safe_span = (min_span > 1e-3f) ? min_span : 1.0f;

    if ((trace == NULL) || (trace->count == 0U)) {
        *out_min = 0.0f;
        *out_max = safe_span;
        return;
    }

    PID_Trace_Sample_t sample;
    (void)pid_trace_get(trace, 0U, &sample);
    float min_v = (sample.target < sample.measured) ? sample.target : sample.measured;
    float max_v = (sample.target > sample.measured) ? sample.target : sample.measured;

    for (uint16_t i = 1U; i < trace->count; ++i) {
        (void)pid_trace_get(trace, i, &sample);
        if (sample.target < min_v) {
            min_v = sample.target;
        }
        if (sample.target > max_v) {
            max_v = sample.target;
        }
        if (sample.measured < min_v) {
            min_v = sample.measured;
        }
        if (sample.measured > max_v) {
            max_v = sample.measured;
        }
    }

    float span = max_v - min_v;
    if (span < safe_span) {
        const float center = 0.5f * (min_v + max_v);
        min_v = center - (0.5f * safe_span);
        max_v = center + (0.5f * safe_span);
        span = safe_span;
    }

    const float margin = 0.1f * span;
    *out_min = min_v - margin;
    *out_max = max_v + margin;
}
