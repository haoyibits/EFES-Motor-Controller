/**
 ******************************************************************************
 * @file           : motor.c
 * @author         : Haoyi Chen
 * @date           : 2025-08-23
 * @brief          : Motor control and PWM output implementation
 ******************************************************************************
 * @details
 * This file implements motor GPIO/encoder initialization, start, direction and
 * shutdown control, and PWM output selection (STM32 TIM3 or FPGA).
 * Persistence lives in motor_config_store.c, overcurrent protection in
 * motor_protection.c and the FPGA UART link in motor_fpga_link.c.
 ******************************************************************************
 */

#include "bsp.h"
#include "motor_fpga_link.h"
#include "systick.h"
#include "SEGGER_RTT.h"

/* External motor encoder handle - defined in event.c */
extern Encoder_HandleTypeDef motor_encoder;

/* Motor current monitor state */
Motor_Current_Monitor_t motor_monitor = {
    .state = MOTOR_STATE_STOPPED,
    .startup_start_time = 0U,
    .overcurrent_count = 0U,
    .current_threshold = CURRENT_RUNNING_THRESHOLD
};

/**
 * @brief Initialize motor control system
 * 
 * @details This function performs complete motor system initialization:
 *          1. Configures motor control GPIO pins as outputs
 *          2. Sets initial motor states (disabled, both direction pins low)
 *          3. Configures encoder GPIO pins for TIM4 encoder mode
 *          4. Initializes encoder with quadrature decoding
 *          5. Starts encoder counting for position feedback
 * 
 * @note Motor control pins:
 *       - PB0 (MOTOR_P_PIN): Motor positive control
 *       - PB1 (MOTOR_M_PIN): Motor negative control  
 *       - PE7 (MOTOR_ENABLE_PIN): Motor enable control
 *       - PB2: Additional GPIO output
 * 
 * @note Encoder pins:
 *       - PD12 (ENCODER_CH1_PIN): Encoder A phase input (TIM4_CH1)
 *       - PD13 (ENCODER_CH2_PIN): Encoder B phase input (TIM4_CH2)
 *
 * @warning This function assumes RCC clocks are already enabled for:
 *          GPIOB, GPIOD, GPIOE, and TIM4 peripherals
 */
void motor_init(void)
{
    /* Configure motor control pins as GPIO outputs */
    gpio_init(GPIOB, 2, GPIO_MODE_OUTPUT, GPIO_OTYPE_PP, GPIO_SPEED_MED, GPIO_NOPULL);    // Additional GPIO output
    gpio_init(MOTOR_P_PORT, MOTOR_P_PIN, GPIO_MODE_OUTPUT, GPIO_OTYPE_PP, GPIO_SPEED_MED, GPIO_NOPULL);        // Motor P control
    gpio_init(MOTOR_M_PORT, MOTOR_M_PIN, GPIO_MODE_OUTPUT, GPIO_OTYPE_PP, GPIO_SPEED_MED, GPIO_NOPULL);        // Motor M control
    gpio_init(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, GPIO_MODE_OUTPUT, GPIO_OTYPE_PP, GPIO_SPEED_MED, GPIO_NOPULL); // Motor enable

    /* Configure motor pin initial states - motor should start in STOPPED state */
    gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 0);    // Initially disable motor for safety
    gpio_write(MOTOR_P_PORT, MOTOR_P_PIN, 0);              // Both direction pins low for safety
    gpio_write(MOTOR_M_PORT, MOTOR_M_PIN, 0);              // Both direction pins low for safety

    //Configure encoder GPIO pins for TIMx in encoder mode
    encoder_gpio_init(ENCODER_TIM, ENCODER_CH1_PORT, ENCODER_CH1_PIN, ENCODER_CH2_PORT, ENCODER_CH2_PIN, ENCODER_AF);  
    
    //Initialize encoder with TIM4
    static Encoder_InitTypeDef encoder_config = {
        .TIMx = ENCODER_TIM,                              // Use TIMx for encoder interface
        .CountsPerRevolution = 4680,                      // 1:90 geared motor: 13 lines × 90 gear ratio × 4 quad decoding = 4680
        .IC1Polarity = ENCODER_IC_POLARITY_RISING,        // A phase rising edge polarity
        .IC2Polarity = ENCODER_IC_POLARITY_RISING,        // B phase rising edge polarity
        .MaxCount = 0xFFFF                                // 16-bit timer maximum count value
    };
    
    // Initialize and start encoder counting 
    if (encoder_init(&motor_encoder, &encoder_config) == DRIVER_STATUS_OK) {
        encoder_start(&motor_encoder);                    // Start counting encoder pulses
    }
}

/**
 * @brief Set motor direction
 * 
 * @param direction Motor direction (0=clockwise, 1=counter-clockwise)
 * 
 * @details Controls motor direction via GPIO pins P/M regardless of PWM source.
 *          This function works with both STM32 and FPGA PWM configurations.
 */
void motor_set_direction(uint8_t direction)
{
    if (direction) {
        gpio_write(MOTOR_P_PORT, MOTOR_P_PIN, 1);        /* Counter-clockwise direction */
        gpio_write(MOTOR_M_PORT, MOTOR_M_PIN, 0);
    } else {
        gpio_write(MOTOR_P_PORT, MOTOR_P_PIN, 0);        /* Clockwise direction */
        gpio_write(MOTOR_M_PORT, MOTOR_M_PIN, 1);
    }
    
    SEGGER_RTT_printf(0, "Motor direction set: %s\r\n", direction ? "Counter-clockwise" : "Clockwise");
}

/**
 * @brief Enable motor with startup current protection
 * 
 * @details Enables motor operation and sets up startup current monitoring.
 *          Should be called after PWM configuration and direction setting.
 */
void motor_start(void)
{
    motor_state_start(&motor_monitor, systick_get_ms(), CURRENT_STARTUP_THRESHOLD);
    
    /* Enable motor */
    gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 1);
    
    SEGGER_RTT_printf(0, "Motor enabled with startup protection\r\n");
}

/**
 * @brief Perform emergency motor shutdown and reset monitoring state
 * 
 * @details This function safely shuts down the motor and resets all control signals:
 *          1. Immediately disables motor enable pin
 *          2. Sets both direction pins to safe state (both low)
 *          3. Resets motor monitoring state to STOPPED
 *          4. Clears overcurrent counter
 */
void motor_emergency_shutdown(void)
{
    /* Immediate motor shutdown */
    gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 0);  /* Disable motor */
    gpio_write(MOTOR_P_PORT, MOTOR_P_PIN, 0);            /* Stop both directions */
    gpio_write(MOTOR_M_PORT, MOTOR_M_PIN, 0);
    
    motor_state_stop(&motor_monitor, CURRENT_RUNNING_THRESHOLD);
}

/**
 * @brief Update motor state and current threshold based on operational conditions
 * 
 * @details This function manages motor state transitions:
 *          - STOPPED: Motor is disabled, no current monitoring needed
 *          - STARTING: Motor just enabled, allows high inrush current for limited time
 *          - RUNNING: Motor in normal operation, strict current protection
 */
void motor_current_state_update(void)
{
    motor_state_update(&motor_monitor,
                       systick_get_ms(),
                       STARTUP_TIMEOUT_MS,
                       CURRENT_RUNNING_THRESHOLD);
}

/**
 * @brief Apply motor configuration based on current settings
 * 
 * @details Configures PWM output source (STM32/FPGA) and applies parameters.
 *          Sends UART commands to FPGA if needed.
 */
void motor_apply_config(void)
{
    const char* source_str = (motor_config.output_source == 0) ? "Disabled" :
                            (motor_config.output_source == 1) ? "STM32" : "FPGA";
    SEGGER_RTT_printf(0, "Applying motor config: Freq=%.1fHz, Duty=%.1f%%, Source=%s (%d)\r\n",
                     motor_config.pwm_frequency, motor_config.pwm_duty_cycle, 
                     source_str, motor_config.output_source);
    
    /* Use unified PWM configuration function */
    motor_pwm_config(motor_config.pwm_frequency, motor_config.pwm_duty_cycle, motor_config.output_source);
    
    /* Handle motor enable/direction for non-disabled modes */
    if (motor_config.output_source > 0) {
        // Set motor direction (controlled by STM32 GPIO for both STM32 and FPGA PWM) */
        motor_set_direction(motor_config.motor_direction);
        // Enable motor */
        motor_start();
    } else {
        motor_emergency_shutdown();
    }
    
    /* Reset protection fault status when applying new config */
    motor_protection_state.protection_fault = 0;
    /* Note: Don't reset restart_attempts here - only reset when motor runs successfully or user manually resets */
    motor_protection_state.fault_display_pending = 0;
}

/**
 * @brief Configure PWM output based on current motor configuration
 * 
 * @param frequency PWM frequency in Hz
 * @param duty_cycle PWM duty cycle in percentage (0-100)
 * @param output_source Output source selection (0=disabled, 1=STM32, 2=FPGA)
 * 
 * @details Handles PWM configuration based on output source:
 *          - STM32: Configures TIM3_CH1 on PB4 for PWM output
 *          - FPGA: Sends PWM parameters via UART
 *          - Disabled: Stops PWM output
 */
void motor_pwm_config(float frequency, float duty_cycle, uint8_t output_source)
{
    switch (output_source) {
        case 0:
            /* Motor disabled - stop PWM output */
            tim_disable(TIM3);
            gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 0);
            (void)motor_send_fpga_packet(frequency, 0.0f, 0U);
            SEGGER_RTT_printf(0, "PWM output disabled\r\n");
            break;
            
        case 1:
            /* STM32 PWM output */
            /* Disable motor first to prevent glitches during configuration */
            gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 0);
            (void)motor_send_fpga_packet(frequency, 0.0f, 0U);
            
            /* Enable TIM3 clock */
            rcc_enable_tim_clock(TIM3);
            
            /* Configure PB4 as alternate function for TIM3_CH1 */
            gpio_init(MOTOR_PWM_PORT, MOTOR_PWM_PIN, GPIO_MODE_AF, GPIO_OTYPE_PP, GPIO_SPEED_HIGH, GPIO_NOPULL);
            gpio_set_af(MOTOR_PWM_PORT, MOTOR_PWM_PIN, MOTOR_PWM_AF);
            
            /* Calculate prescaler and period for desired frequency */
            uint32_t timer_clock = 84000000; // 84 MHz APB1 timer clock
            uint32_t desired_freq = (uint32_t)frequency;
            
            /* Find optimal prescaler and period combination */
            uint32_t prescaler = 1;
            uint32_t period = timer_clock / (prescaler * desired_freq);
            
            /* Adjust prescaler if period is too large (max 65535) */
            while (period > 65535 && prescaler < 65536) {
                prescaler *= 2;
                period = timer_clock / (prescaler * desired_freq);
            }
            
            /* Always disable timer first for clean reconfiguration */
            tim_disable(TIM3);
            
            /* Configure timer with calculated values */
            TIM_InitTypeDef tim_init_config = {
                .Prescaler = prescaler - 1,
                .Period = period - 1,
                .ClockDivision = TIM_CLOCKDIVISION_DIV1,
                .CounterMode = TIM_COUNTERMODE_UP
            };
            
            tim_init(TIM3, &tim_init_config);
            
            /* Use startup boost if duty cycle is low */
            float startup_duty = duty_cycle;
            if (duty_cycle < 70.0f) {
                startup_duty = 85.0f;  // Use higher duty cycle for reliable startup
                SEGGER_RTT_printf(0, "Using startup boost: %.1f%% -> %.1f%%\r\n", duty_cycle, startup_duty);
            }
            
            /* Calculate PWM pulse value for startup duty cycle */
            uint32_t pulse = (uint32_t)((startup_duty / 100.0f) * period);
            
            /* Configure PWM channel 1 */
            TIM_PWM_ConfigTypeDef pwm_config = {
                .Channel = TIM_CHANNEL_1,
                .Pulse = pulse,
                .OCMode = TIM_OCMODE_PWM1,
                .OCPolarity = TIM_OCPOLARITY_HIGH
            };
            
            tim_pwm_config(TIM3, &pwm_config);
            
            /* Ensure PWM output is properly enabled */
            TIM3->CR1 |= TIM_CR1_ARPE;  // Enable auto-reload preload
            TIM3->EGR |= TIM_EGR_UG;    // Generate update event to load all values
            
            tim_enable(TIM3);
            
            /* Wait for PWM to stabilize */
            for (volatile int i = 0; i < 10000; i++);
            
            SEGGER_RTT_printf(0, "STM32 PWM configured: %.1fHz, %.1f%% on PB4 (TIM3_CH1)\r\n", frequency, duty_cycle);
            SEGGER_RTT_printf(0, "TIM3 registers: PSC=%lu, ARR=%lu, CCR1=%lu, CR1=0x%lx, CCER=0x%lx\r\n", 
                             TIM3->PSC, TIM3->ARR, TIM3->CCR1, TIM3->CR1, TIM3->CCER);
            
            /* Enable motor after PWM is stable */
            gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 1);
            SEGGER_RTT_printf(0, "Motor enabled after PWM stabilization\r\n");
            
            /* If we used startup boost, wait then reduce to target duty cycle */
            if (startup_duty != duty_cycle) {
                /* Wait for motor to start */
                for (volatile int i = 0; i < 500000; i++);  // ~100ms delay at 84MHz
                
                /* Now set the target duty cycle */
                uint32_t target_pulse = (uint32_t)((duty_cycle / 100.0f) * period);
                TIM3->CCR1 = target_pulse;
                TIM3->EGR |= TIM_EGR_UG;  // Update immediately
                
                SEGGER_RTT_printf(0, "Startup complete, reduced to target: %.1f%%\r\n", duty_cycle);
            }
            break;
            
        case 2:
            /* FPGA PWM output - send via UART */
            /* Disable STM32 PWM if it was running */
            tim_disable(TIM3);
            gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 0);
            /* Send FPGA PWM command (only frequency and duty cycle) */
            motor_send_fpga_command(frequency, duty_cycle);
        gpio_write(MOTOR_ENABLE_PORT, MOTOR_ENABLE_PIN, 1);
            SEGGER_RTT_printf(0, "FPGA PWM command sent: %.1fHz, %.1f%%\r\n", frequency, duty_cycle);
            break;
            
        default:
            SEGGER_RTT_printf(0, "Invalid output source: %d\r\n", output_source);
            break;
    }
}
