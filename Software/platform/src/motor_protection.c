/**
 ******************************************************************************
 * @file           : motor_protection.c
 * @author         : Haoyi Chen
 * @date           : 2025-08-23
 * @brief          : Motor overcurrent protection and auto-restart
 ******************************************************************************
 * @details
 * This file implements overcurrent detection, auto-restart scheduling, the
 * user retry decision, and the notification callback used to report
 * protection events without depending on the UI.
 ******************************************************************************
 */

#include "bsp.h"
#include "systick.h"
#include "SEGGER_RTT.h"

/* Global motor protection state */
Motor_Protection_State_t motor_protection_state;

static Motor_Notification_Callback_t motor_notification_callback;

void motor_set_notification_callback(Motor_Notification_Callback_t callback)
{
    motor_notification_callback = callback;
}

static void motor_notify(Motor_Notification_t notification)
{
    if (motor_notification_callback != NULL) {
        motor_notification_callback(notification);
    }
}

/**
 * @brief Initialize motor protection system
 * 
 * @details Initializes protection state and sets default values.
 */
void motor_protection_init(void)
{
    motor_protection_state.protection_fault = 0;
    motor_protection_state.restart_attempts = 0;
    motor_protection_state.last_fault_time = 0;
    motor_protection_state.restart_scheduled_time = 0;
    motor_protection_state.fault_display_pending = 0;
    motor_protection_state.waiting_user_decision = 0;
    motor_protection_state.user_decision_retry = 0;
    
    SEGGER_RTT_printf(0, "Motor protection system initialized\r\n");
}

/**
 * @brief Update motor protection state and handle auto-restart logic
 * 
 * @details Manages overcurrent protection, restart attempts, and fault displays.
 */
void motor_protection_update(void)
{
    uint32_t current_time = systick_get_ms();
    
    /* Check if motor protection is enabled */
    if (!motor_config.overcurrent_protection) {
        return;
    }
    
    /* If motor is running normally for 10 seconds without fault, reset restart attempts */
    static uint32_t last_successful_run_time = 0;
    if (!motor_protection_state.protection_fault && motor_config.output_source > 0) {
        if (last_successful_run_time == 0) {
            last_successful_run_time = current_time;
        } else if ((current_time - last_successful_run_time) > 10000) { // 10 seconds
            if (motor_protection_state.restart_attempts > 0) {
                SEGGER_RTT_printf(0, "Motor running successfully - resetting restart attempts\r\n");
                motor_protection_state.restart_attempts = 0;
            }
            last_successful_run_time = current_time; // Update for next check
        }
    } else {
        last_successful_run_time = 0; // Reset timer if motor is not running or has fault
    }
    
    /* Check for current overcurrent condition using appropriate threshold */
    extern volatile uint16_t current_adcAverage;
    uint16_t current_threshold = (motor_monitor.state == MOTOR_STATE_STARTING) ? 
                                CURRENT_STARTUP_THRESHOLD : CURRENT_RUNNING_THRESHOLD;
    
    if (current_adcAverage > current_threshold) {
        /* Overcurrent detected */
        if (!motor_protection_state.protection_fault) {
            /* New fault detected */
            motor_protection_state.protection_fault = 1;
            motor_protection_state.last_fault_time = current_time;
            
            /* Emergency shutdown */
            motor_emergency_shutdown();
            
            SEGGER_RTT_printf(0, "Overcurrent fault detected! Current: %d\r\n", current_adcAverage);
            
            /* Show overcurrent fault popup */
            motor_notify(MOTOR_NOTIFICATION_OVERCURRENT);
            
            /* Schedule restart if auto-restart is enabled */
            if (motor_config.auto_restart_enable && 
                motor_protection_state.restart_attempts < motor_config.max_restart_attempts) {
                motor_protection_state.restart_scheduled_time = 
                    current_time + motor_config.auto_restart_delay_ms;
                SEGGER_RTT_printf(0, "Auto-restart scheduled in %d ms (attempt %d/%d)\r\n",
                                 motor_config.auto_restart_delay_ms,
                                 motor_protection_state.restart_attempts + 1,
                                 motor_config.max_restart_attempts);
            } else {
                /* Maximum attempts reached or auto-restart disabled */
                motor_protection_state.fault_display_pending = 1;
                if (motor_protection_state.restart_attempts >= motor_config.max_restart_attempts) {
                    SEGGER_RTT_printf(0, "Maximum restart attempts exceeded - showing user decision popup\r\n");
                    motor_protection_state.waiting_user_decision = 1;
                    motor_notify(MOTOR_NOTIFICATION_MAX_RESTARTS);
                }
            }
        }
    }
    
    /* Handle auto-restart logic */
    if (motor_protection_state.protection_fault && 
        motor_config.auto_restart_enable &&
        motor_protection_state.restart_attempts < motor_config.max_restart_attempts &&
        motor_protection_state.restart_scheduled_time > 0 &&
        current_time >= motor_protection_state.restart_scheduled_time) {
        
        /* Time to attempt restart */
        motor_protection_state.restart_attempts++;
        motor_protection_state.restart_scheduled_time = 0;
        motor_protection_state.protection_fault = 0;
        
        SEGGER_RTT_printf(0, "Attempting auto-restart (attempt %d/%d)\r\n",
                         motor_protection_state.restart_attempts,
                         motor_config.max_restart_attempts);
        
        /* Show motor restart popup */
        motor_notify(MOTOR_NOTIFICATION_RESTARTING);
        
        /* Apply current motor configuration */
        motor_apply_config();
    }
}

/**
 * @brief Handle user decision for motor restart after max attempts
 * 
 * @param retry 1 to retry motor start, 0 to cancel and disable motor
 */
void motor_handle_user_decision(uint8_t retry)
{
    if (!motor_protection_state.waiting_user_decision) {
        return; // Not waiting for decision
    }
    
    motor_protection_state.waiting_user_decision = 0;
    motor_protection_state.user_decision_retry = retry;
    
    if (retry) {
        SEGGER_RTT_printf(0, "User chose to retry motor start\r\n");
        /* Reset restart attempts and try again */
        motor_protection_state.restart_attempts = 0;
        motor_protection_state.protection_fault = 0;
        motor_apply_config();
    } else {
        SEGGER_RTT_printf(0, "User chose to cancel motor operation\r\n");
        /* Disable motor completely */
        motor_emergency_shutdown();
        motor_config.output_source = 0; // Set to disabled
        motor_config_save_to_flash();   // Save disabled state
    }
}
