/**
 ******************************************************************************
 * @file           : ui_menu.h
 * @brief          : Motor monitor menu tree, windows, and their callbacks
 ******************************************************************************
 * @details
 * Project-specific content built on top of the generic, vendored
 * `drivers/oled_ui_core/OLED_UI` menu engine: the actual `MenuPage`/`MenuItem`
 * tree for the motor monitor UI, the setting windows (sliders bound to
 * `motor_ui_model`), and the callbacks that wire menu selections to the
 * motor domain via `motor_ui_model.h`. `motor_ui_model.c` is the only
 * application file allowed to include this header, so the rest of the
 * application never touches OLED UI internals directly.
 ******************************************************************************
 */

#ifndef UI_MENU_H
#define UI_MENU_H
/* Detect C++ compiler for extern "C" linkage */
#ifdef __cplusplus
extern "C" {
#endif
#include "OLED_UI.h"

/* Forward declarations of the menu item arrays defined in ui_menu.c */
extern MenuItem MainMenuItems[],MotorMenuItems[],PWMControlMenuItems[],PIDControlMenuItems[],PIDPositionMenuItems[],PIDCurveMenuItems[],OutputSourceMenuItems[],MotorDirectionMenuItems[],ProtectionMenuItems[],DeviceInfoMenuItems[],
MaxRestartDecisionMenuItems[],AboutOLED_UIMenuItems[],DrawMenuItems[],MoreMenuItems[],Font8MenuItems[] ,Font12MenuItems[] ,
Font16MenuItems[] ,Font20MenuItems[],LongMenuItems[],SpringMenuItems[],LongListMenuItems[],SmallAreaMenuItems[];

/* Forward declarations of the menu pages defined in ui_menu.c */
extern MenuPage MainMenuPage,MotorMenuPage,PWMControlMenuPage,PIDControlMenuPage,PIDPositionMenuPage,PIDSpeedCurvePage,PIDPositionCurvePage,OutputSourceMenuPage,MotorDirectionMenuPage,PIDDirectionMenuPage,PIDPosDirectionMenuPage,ProtectionMenuPage,DeviceInfoMenuPage,
MaxRestartDecisionMenuPage,AboutOLED_UIMenuPage,DrawMenuPage,MoreMenuPage,Font8MenuPage,Font12MenuPage,Font16MenuPage,
Font20MenuPage,LongMenuPage,SpringMenuPage,LongListMenuPage,SmallAreaMenuPage;

/**
 * @brief Update UI variables from motor configuration
 */
void motor_ui_update_from_config(void);

/**
 * @brief Protection settings save callback
 */
void ProtectionSaveCallback(void);

/**
 * @brief Output source selection callbacks (menu item action for each choice).
 * @details Set PWM output source to Disabled / STM32 (internal PID) / FPGA
 *          respectively and commit the change immediately.
 */
void SetOutputSourceDisabled(void);
void SetOutputSourceSTM32(void);
void SetOutputSourceFPGA(void);

/**
 * @brief Motor direction selection callbacks (menu item action for each choice).
 * @details Set the motor direction to clockwise / counter-clockwise
 *          respectively, commit, and return to the parent menu.
 */
void SetDirectionClockwise(void);
void SetDirectionCounterclockwise(void);

/**
 * @brief Overcurrent protection popup functions.
 * @details Each opens the corresponding transient (or, for the max-attempts
 *          case, persistent) popup window; see motor_ui_notify_* in
 *          motor_ui_model.h for the application-layer wrappers callers should
 *          use instead of calling these directly.
 */
void ShowOvercurrentFaultPopup(void);
void ShowMotorRestartPopup(void);
void ShowMaxAttemptsReachedPopup(void);

/**
 * @brief User decision callbacks for the max-restart-attempts menu.
 * @details Forward the user's retry/cancel choice to motor_handle_user_decision()
 *          and return to the previous menu.
 */
void UserDecisionRetryMotor(void);
void UserDecisionCancelMotor(void);

/**
 * @brief Open PID parameter setting windows (edit flow entry points).
 */
void PIDTargetSpeedSettingWindow(void);
void SpeedPIDKpSettingWindow(void);
void SpeedPIDKiSettingWindow(void);
void SpeedPIDKdSettingWindow(void);
void PIDTargetRevsSettingWindow(void);
void PosPIDKpSettingWindow(void);
void PosPIDKiSettingWindow(void);
void PosPIDKdSettingWindow(void);

/**
 * @brief Motor control submenu entry callbacks.
 * @details Invoked via `General_OnEnter` when entering the PWM Control /
 *          PID Speed Control / PID Position Control submenu: switches the
 *          motor control mode, re-syncs the UI view model, and applies the
 *          config if the motor is enabled.
 */
void PWMControlMenuCallback(void);
void PIDSpeedControlMenuCallback(void);
void PIDPositionControlMenuCallback(void);


#ifdef __cplusplus
}  // extern "C"
#endif

#endif
