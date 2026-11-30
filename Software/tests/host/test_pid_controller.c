#include <assert.h>
#include <math.h>
#include <stddef.h>

#include "pid_controller.h"

static bool approx_equal(float a, float b, float eps)
{
    return fabsf(a - b) <= eps;
}

static void test_pid_formula_exact(void)
{
    PID_Controller_t pid;
    pid_controller_init(&pid, 2.0f, 0.5f, 1.0f, -100.0f, 100.0f);
    pid_controller_set_integral_limits(&pid, -1000.0f, 1000.0f);

    /* Step 1: error = 10, integral = 10, derivative = 0 (first step)
     * out = 2*10 + 0.5*10 + 1*0 = 25.0
     */
    float out1 = pid_controller_compute(&pid, 10.0f, 0.0f);
    assert(approx_equal(out1, 25.0f, 1e-5f));

    /* Step 2: error = 6, integral = 16, derivative = 6 - 10 = -4
     * out = 2*6 + 0.5*16 + 1*(-4) = 12 + 8 - 4 = 16.0
     */
    float out2 = pid_controller_compute(&pid, 10.0f, 4.0f);
    assert(approx_equal(out2, 16.0f, 1e-5f));

    /* Step 3: error = 2, integral = 18, derivative = 2 - 6 = -4
     * out = 2*2 + 0.5*18 + 1*(-4) = 4 + 9 - 4 = 9.0
     */
    float out3 = pid_controller_compute(&pid, 10.0f, 8.0f);
    assert(approx_equal(out3, 9.0f, 1e-5f));
}

static void test_pid_saturation_and_anti_windup(void)
{
    PID_Controller_t pid;
    pid_controller_init(&pid, 1.0f, 1.0f, 0.0f, 0.0f, 100.0f);
    pid_controller_set_integral_limits(&pid, -50.0f, 50.0f);

    /* Large positive error saturates both integral and output */
    for (int i = 0; i < 20; ++i) {
        float out = pid_controller_compute(&pid, 1000.0f, 0.0f);
        assert(approx_equal(out, 100.0f, 1e-5f));
    }
    assert(approx_equal(pid.integral, 50.0f, 1e-5f));

    /* Negative output clamps to output_min = 0 */
    pid_controller_reset(&pid);
    float out_neg = pid_controller_compute(&pid, 0.0f, 50.0f);
    assert(approx_equal(out_neg, 0.0f, 1e-5f));
}

static void test_pid_deadband_and_reset(void)
{
    PID_Controller_t pid;
    pid_controller_init(&pid, 40.0f, 1.0f, 5.0f, -100.0f, 100.0f);
    pid_controller_set_deadband(&pid, 0.01f);

    /* Inside deadband: output is 0 and integral does not accumulate */
    float out = pid_controller_compute(&pid, 1.0f, 0.995f);
    assert(approx_equal(out, 0.0f, 1e-5f));
    assert(approx_equal(pid.integral, 0.0f, 1e-5f));

    /* Outside deadband: produces non-zero output */
    out = pid_controller_compute(&pid, 1.0f, 0.5f);
    assert(out > 0.0f);

    /* Reset clears state cleanly */
    pid_controller_reset(&pid);
    assert(approx_equal(pid.integral, 0.0f, 1e-5f));
    assert(approx_equal(pid.prev_error, 0.0f, 1e-5f));
    assert(!pid.has_prev_error);
}

static void test_pid_speed_convergence(void)
{
    PID_Controller_t speed_pid;
    pid_controller_init(&speed_pid, 0.05f, 0.02f, 0.01f, 0.0f, 100.0f);
    pid_controller_set_integral_limits(&speed_pid, -10000.0f, 10000.0f);

    /* Simple first-order plant: rpm approaches 30 * duty */
    float rpm = 0.0f;
    const float target_rpm = 1500.0f;
    for (int step = 0; step < 100; ++step) {
        float duty = pid_controller_compute(&speed_pid, target_rpm, rpm);
        rpm += 0.25f * ((30.0f * duty) - rpm);
    }
    assert(fabsf(target_rpm - rpm) < 5.0f);
}

static void test_pid_position_convergence(void)
{
    PID_Controller_t pos_pid;
    pid_controller_init(&pos_pid, 40.0f, 0.05f, 15.0f, -100.0f, 100.0f);
    pid_controller_set_integral_limits(&pos_pid, -200.0f, 200.0f);
    pid_controller_set_deadband(&pos_pid, 0.01f);

    /* Simple integrator plant: position changes proportional to signed duty */
    float revs = 0.0f;
    const float target_revs = 5.0f;
    for (int step = 0; step < 200; ++step) {
        float out = pid_controller_compute(&pos_pid, target_revs, revs);
        revs += 0.005f * out;
    }
    assert(fabsf(target_revs - revs) <= 0.015f);

    /* Negative target (reverse direction) also converges */
    pid_controller_reset(&pos_pid);
    revs = 0.0f;
    const float neg_target = -3.0f;
    for (int step = 0; step < 200; ++step) {
        float out = pid_controller_compute(&pos_pid, neg_target, revs);
        revs += 0.005f * out;
    }
    assert(fabsf(neg_target - revs) <= 0.015f);
}

static void test_pid_trace_ring_buffer_and_bounds(void)
{
    PID_Trace_t trace;
    PID_Trace_Sample_t sample;
    float y_min = 0.0f;
    float y_max = 0.0f;

    pid_trace_reset(&trace);
    assert(pid_trace_count(&trace) == 0U);
    assert(!pid_trace_latest(&trace, &sample));

    pid_trace_compute_bounds(&trace, 100.0f, &y_min, &y_max);
    assert(approx_equal(y_min, 0.0f, 1e-5f));
    assert(approx_equal(y_max, 100.0f, 1e-5f));

    /* Push more than PID_TRACE_CAPACITY samples to exercise wrap-around */
    for (uint16_t i = 0U; i < (PID_TRACE_CAPACITY + 10U); ++i) {
        pid_trace_push(&trace, 50.0f, (float)i, 25.0f);
    }

    assert(pid_trace_count(&trace) == PID_TRACE_CAPACITY);
    assert(pid_trace_get(&trace, 0U, &sample));
    assert(approx_equal(sample.measured, 10.0f, 1e-5f));

    assert(pid_trace_latest(&trace, &sample));
    assert(approx_equal(sample.measured, (float)(PID_TRACE_CAPACITY + 9U), 1e-5f));
    assert(approx_equal(sample.target, 50.0f, 1e-5f));

    pid_trace_compute_bounds(&trace, 10.0f, &y_min, &y_max);
    assert(y_min < 10.0f);
    assert(y_max > (float)(PID_TRACE_CAPACITY + 9U));
}

int main(void)
{
    test_pid_formula_exact();
    test_pid_saturation_and_anti_windup();
    test_pid_deadband_and_reset();
    test_pid_speed_convergence();
    test_pid_position_convergence();
    test_pid_trace_ring_buffer_and_bounds();
    return 0;
}
