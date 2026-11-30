/**
 ******************************************************************************
 * @file           : ui_menu.c
 * @author         : Haoyi Chen
 * @brief          : Motor monitor menu tree, windows, and their callbacks
 ******************************************************************************
 * @details
 * Defines the concrete `MenuPage`/`MenuItem`/`MenuWindow` data for the OLED
 * menu (main tiles menu, motor settings, protection settings, device info,
 * ...) on top of the generic `drivers/oled_ui_core/OLED_UI` engine, plus the
 * callbacks that translate menu actions into calls on `motor_ui_model.h`.
 * See ui_menu.h for the layering rule this file exists to preserve: it is
 * the only application file allowed to include `OLED_UI.h`.
 ******************************************************************************
 */

#include "ui_menu.h"
#include "motor.h"
#include "SEGGER_RTT.h"
#include "motor_ui_model.h"

#include <stdio.h>

/* Motor Monitor Menu Data - Main interface with PWM settings, overcurrent protection, and device info */

/* External motor control variables from motor.c */
extern Motor_Config_t motor_config;

/* UI system control variables (defined by the OLED_UI engine) */
extern bool ColorMode;
extern bool OLED_UI_ShowFps;
extern int32_t OLED_UI_Brightness;

/** @brief Current limit shown in the UI; not persisted to flash (display-only for now). */
static float motor_current_limit = 2.0f;

static void MotorConfigWindowConfirm(void);
static void MotorConfigWindowCancel(void);

static int16_t MapPIDValueToY(float value, float min_val, float max_val,
                              int16_t top_y, int16_t height)
{
	if (height <= 1) {
		return top_y;
	}

	float span = max_val - min_val;
	float norm = (span > 1e-6f) ? ((value - min_val) / span) : 0.5f;
	if (norm < 0.0f) {
		norm = 0.0f;
	} else if (norm > 1.0f) {
		norm = 1.0f;
	}

	return (int16_t)(top_y + (height - 1) - (int16_t)(norm * (float)(height - 1) + 0.5f));
}

/**
 * @brief Render a real-time PID target/measured curve widget on the OLED.
 *
 * @details Draws a 1-line telemetry header (Target, Measured, Output) followed
 *          by a framed scrolling plot where Target is drawn as a dotted line
 *          and Measured is drawn as a solid polyline.
 */
static void DrawPIDCurveWidget(int16_t x, int16_t y, int16_t width, int16_t height,
                               bool is_position_mode)
{
	if ((width < 16) || (height < 16)) {
		return;
	}

	OLED_ClearArea(x, y, width, height);

	const PID_Trace_t *trace = motor_pid_get_trace();
	const uint16_t count = pid_trace_count(trace);
	char header[24];

	PID_Trace_Sample_t latest;
	if (pid_trace_latest(trace, &latest)) {
		if (is_position_mode) {
			snprintf(header, sizeof(header), "T:%.1f M:%.1f O:%d",
			         (double)latest.target, (double)latest.measured, (int)latest.output);
		} else {
			snprintf(header, sizeof(header), "T:%d M:%d O:%d%%",
			         (int)latest.target, (int)latest.measured, (int)latest.output);
		}
	} else {
		if (is_position_mode) {
			snprintf(header, sizeof(header), "T:%.1f rev (IDLE)",
			         (double)motor_config.pid_target_revolutions);
		} else {
			int target_rpm = (int)(motor_config.motor_max_rpm *
			                       (motor_config.pid_target_speed_percent / 100.0f));
			snprintf(header, sizeof(header), "T:%d RPM (IDLE)", target_rpm);
		}
	}

	OLED_ShowString(x, y, header, OLED_6X8_HALF);

	const int16_t plot_x = x;
	const int16_t plot_y = (int16_t)(y + 9);
	const int16_t plot_w = width;
	const int16_t plot_h = (int16_t)(height - 9);
	if ((plot_w < 6) || (plot_h < 6)) {
		return;
	}

	OLED_DrawRectangle(plot_x, plot_y, plot_w, plot_h, OLED_UNFILLED);

	const int16_t inner_x = (int16_t)(plot_x + 1);
	const int16_t inner_y = (int16_t)(plot_y + 1);
	const int16_t inner_w = (int16_t)(plot_w - 2);
	const int16_t inner_h = (int16_t)(plot_h - 2);

	if (count == 0U) {
		const int16_t mid_y = (int16_t)(inner_y + (inner_h / 2));
		for (int16_t px = inner_x; px < (inner_x + inner_w); px += 3) {
			OLED_DrawPoint(px, mid_y);
		}
		return;
	}

	float y_min = 0.0f;
	float y_max = 1.0f;
	pid_trace_compute_bounds(trace, is_position_mode ? 0.5f : 100.0f, &y_min, &y_max);

	int16_t prev_x = inner_x;
	int16_t prev_meas_y = inner_y;

	for (uint16_t i = 0U; i < count; ++i) {
		PID_Trace_Sample_t sample;
		if (!pid_trace_get(trace, i, &sample)) {
			break;
		}

		const int16_t px = (int16_t)(inner_x +
		    (((int32_t)i * (inner_w - 1)) / (int32_t)(PID_TRACE_CAPACITY - 1U)));
		const int16_t target_y = MapPIDValueToY(sample.target, y_min, y_max, inner_y, inner_h);
		const int16_t meas_y = MapPIDValueToY(sample.measured, y_min, y_max, inner_y, inner_h);

		/* Dotted reference line for target setpoint */
		OLED_DrawPoint(px, target_y);

		/* Solid polyline for measured feedback */
		if (i == 0U) {
			OLED_DrawPoint(px, meas_y);
		} else {
			OLED_DrawLine(prev_x, prev_meas_y, px, meas_y);
		}

		prev_x = px;
		prev_meas_y = meas_y;
	}
}

static void DrawPIDSpeedCurveInline(void)
{
	DrawPIDCurveWidget(0, 29, OLED_WIDTH, 35, false);
}

static void DrawPIDPositionCurveInline(void)
{
	DrawPIDCurveWidget(0, 29, OLED_WIDTH, 35, true);
}

static void DrawPIDSpeedCurveFull(void)
{
	DrawPIDCurveWidget(0, 12, OLED_WIDTH, 52, false);
}

static void DrawPIDPositionCurveFull(void)
{
	DrawPIDCurveWidget(0, 12, OLED_WIDTH, 52, true);
}

/** @brief Shared animation speed for menu transitions (see `General_MovingSpeed`). */
#define SPEED 8

/** @brief Transient popup shown when overcurrent protection trips. */
MenuWindow OvercurrentFaultWindow = {
	.General_Width = 110,
	.General_Height = 40,
	.Text_String = "OVERCURRENT FAULT!",
	.Text_FontSize = OLED_UI_FONT_8,
	.Text_FontSideDistance = 8,
	.Text_FontTopDistance = 15,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 2.0f,
};

/** @brief Transient popup shown while the motor is auto-restarting. */
MenuWindow MotorRestartWindow = {
	.General_Width = 110,
	.General_Height = 40,
	.Text_String = "Restarting...",
	.Text_FontSize = OLED_UI_FONT_8,
	.Text_FontSideDistance = 12,
	.Text_FontTopDistance = 15,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 1.5f,
};

/** @brief Persistent popup shown once max restart attempts is reached (@see General_ContinueTime = -1). */
MenuWindow SystemRestartWindow = {
	.General_Width = 120,
	.General_Height = 50,
	.Text_String = "!!Motor status is abnormal. Please manually restart!!",
	.Text_FontSize = OLED_UI_FONT_8,
	.Text_FontSideDistance = 5,
	.Text_FontTopDistance = 20,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = -1.0f,  /* Negative value means permanent window */
};

/** @brief Menu items for the "max restart attempts reached" decision list. */
MenuItem MaxRestartDecisionMenuItems[] = {
	{.General_item_text = "Retry Motor Start",.General_callback = UserDecisionRetryMotor,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_IntBox = NULL},
	{.General_item_text = "Cancel & Disable",.General_callback = UserDecisionCancelMotor,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_IntBox = NULL},
	{.General_item_text = NULL}  /* Terminator */
};

/** @brief Menu page for the "max restart attempts reached" decision list. */
MenuPage MaxRestartDecisionMenuPage = {
	.General_MenuType = MENU_TYPE_LIST,
	.General_MovingSpeed = SPEED,
	.General_CursorStyle = 0,
	.General_MoveStyle = 0,
	.General_FontSize = OLED_UI_FONT_12,
	.General_ParentMenuPage = &MainMenuPage,
	.General_MenuItems = MaxRestartDecisionMenuItems,
	.General_LineSpace = 2,
	.General_ShowAuxiliaryFunction = NULL,
};

/** @brief PWM duty cycle setting window (bound to motor_ui_model.pwm_duty_percent). */
MenuWindow PWMDutyWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "PWM Duty %",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pwm_duty_percent,
	.Prob_DataStep = 1.0f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief PWM frequency setting window (bound to motor_ui_model.pwm_frequency_khz). */
MenuWindow PWMFrequencyWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "PWM Freq kHz",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pwm_frequency_khz,
	.Prob_DataStep = 1.0f,
	.Prob_MinData = 1.0f,
	.Prob_MaxData = 50.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Auto-restart delay setting window (bound to motor_ui_model.restart_delay_ms). */
MenuWindow RestartDelayWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Restart Delay ms",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Int = &motor_ui_model.restart_delay_ms,
	.Prob_DataStep = 500,
	.Prob_MinData = 1000,
	.Prob_MaxData = 60000,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Max restart attempts setting window (bound to motor_ui_model.max_restart_attempts). */
MenuWindow MaxRestartAttemptsWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Max Attempts",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Int = &motor_ui_model.max_restart_attempts,
	.Prob_DataStep = 1,
	.Prob_MinData = 1,
	.Prob_MaxData = 10,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Current limit setting window (UI-only, not yet persisted to config). */
MenuWindow CurrentLimitWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Current Limit A",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,

	.Prob_Data_Float = &motor_current_limit,
	.Prob_DataStep = 0.1f,
	.Prob_MinData = 0.1f,
	.Prob_MaxData = 5.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief OLED screen brightness setting window. */
MenuWindow SetBrightnessWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Screen Brightness",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,

	.Prob_Data_Int = &OLED_UI_Brightness,
	.Prob_DataStep = 5,
	.Prob_MinData = 5,
	.Prob_MaxData = 255,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief PID target speed setting window (percentage of motor_max_rpm). */
MenuWindow PIDTargetSpeedWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Target Speed %",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pid_target_speed_percent,
	.Prob_DataStep = 5.0f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Speed PID Kp setting window. */
MenuWindow SpeedPIDKpWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Speed Kp",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.speed_pid_kp,
	.Prob_DataStep = 0.01f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Speed PID Ki setting window. */
MenuWindow SpeedPIDKiWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Speed Ki",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.speed_pid_ki,
	.Prob_DataStep = 0.005f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Speed PID Kd setting window. */
MenuWindow SpeedPIDKdWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Speed Kd",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.speed_pid_kd,
	.Prob_DataStep = 0.01f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Position PID target distance setting window (in revolutions). */
MenuWindow PIDTargetRevsWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Target Revs",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pid_target_revolutions,
	.Prob_DataStep = 0.5f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Position PID Kp setting window. */
MenuWindow PosPIDKpWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Pos Kp",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pos_pid_kp,
	.Prob_DataStep = 1.0f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 500.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Position PID Ki setting window. */
MenuWindow PosPIDKiWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Pos Ki",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pos_pid_ki,
	.Prob_DataStep = 0.05f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 100.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};

/** @brief Position PID Kd setting window. */
MenuWindow PosPIDKdWindow = {
	.General_Width = 80,
	.General_Height = 28,
	.Text_String = "Pos Kd",
	.Text_FontSize = OLED_UI_FONT_12,
	.Text_FontSideDistance = 4,
	.Text_FontTopDistance = 3,
	.General_WindowType = WINDOW_ROUNDRECTANGLE,
	.General_ContinueTime = 4.0f,
	.General_OnConfirm = MotorConfigWindowConfirm,
	.General_OnCancel = MotorConfigWindowCancel,

	.Prob_Data_Float = &motor_ui_model.pos_pid_kd,
	.Prob_DataStep = 0.5f,
	.Prob_MinData = 0.0f,
	.Prob_MaxData = 200.0f,
	.Prob_BottomDistance = 3,
	.Prob_LineHeight = 8,
	.Prob_SideDistance = 4,
};


/**
 * @brief Start editing a config field and open its setting window.
 * @details Shared helper behind all the single-field setting windows below:
 *          opens a transaction via motor_ui_begin_edit() then shows @p window,
 *          which is wired to call MotorConfigWindowConfirm()/Cancel() on exit.
 * @param field Field being edited.
 * @param window Window to display for the edit.
 */
static void MotorConfigWindowBegin(Motor_UI_Field_t field, MenuWindow *window)
{
	motor_ui_begin_edit(field);
	OLED_UI_CreateWindow(window);
}

/** @brief Shared `General_OnConfirm` handler: commits the pending field edit. */
static void MotorConfigWindowConfirm(void)
{
	if (!motor_ui_confirm_edit()) {
		SEGGER_RTT_printf(0, "UI: Configuration commit rejected\r\n");
	}
}

/** @brief Shared `General_OnCancel` handler: discards the pending field edit. */
static void MotorConfigWindowCancel(void)
{
	motor_ui_cancel_edit();
}

/** @brief Open the PWM duty cycle setting window. */
void PWMDutySettingWindow(void)
{
	MotorConfigWindowBegin(MOTOR_UI_FIELD_PWM_DUTY, &PWMDutyWindow);
}

/** @brief Open the PWM frequency setting window. */
void PWMFrequencySettingWindow(void)
{
	MotorConfigWindowBegin(MOTOR_UI_FIELD_PWM_FREQUENCY, &PWMFrequencyWindow);
}

/** @brief Open the auto-restart delay setting window. */
void RestartDelaySettingWindow(void)
{
	MotorConfigWindowBegin(MOTOR_UI_FIELD_RESTART_DELAY, &RestartDelayWindow);
}

/** @brief Open the max restart attempts setting window. */
void MaxRestartAttemptsSettingWindow(void)
{
	MotorConfigWindowBegin(MOTOR_UI_FIELD_MAX_RESTART_ATTEMPTS, &MaxRestartAttemptsWindow);
}

/**
 * @brief Protection settings save callback
 */
void ProtectionSaveCallback(void){
	(void)motor_ui_commit_protection();
}

/**
 * @brief Set the output source and return to the parent menu.
 * @param output_source New output source selector (0=Disabled, 1=STM32, 2=FPGA).
 */
static void SetOutputSource(uint8_t output_source)
{
	(void)motor_ui_set_output_source(output_source);
	OLED_UI_Back();
}

/**
 * @brief Output Source Selection Functions
 */
void SetOutputSourceDisabled(void){
	SEGGER_RTT_printf(0, "UI: Setting output source to Disabled\r\n");
	SetOutputSource(0U);
}

void SetOutputSourceSTM32(void){
	SEGGER_RTT_printf(0, "UI: Setting output source to STM32\r\n");
	SetOutputSource(1U);
}

void SetOutputSourceFPGA(void){
	SEGGER_RTT_printf(0, "UI: Setting output source to FPGA\r\n");
	SetOutputSource(2U);
}

/**
 * @brief Motor Direction Selection Functions
 */
void SetDirectionClockwise(void){
	(void)motor_ui_set_direction(0U);
	OLED_UI_Back();
}

void SetDirectionCounterclockwise(void){
	(void)motor_ui_set_direction(1U);
	OLED_UI_Back();
}

/**
 * @brief Create current limit setting window
 */
void CurrentLimitSettingWindow(void){
	OLED_UI_CreateWindow(&CurrentLimitWindow);
}

/**
 * @brief Create screen brightness setting window
 */
void BrightnessWindow(void){
	OLED_UI_CreateWindow(&SetBrightnessWindow);
}

/**
 * @brief Create PID target speed setting window
 */
void PIDTargetSpeedSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_PID_TARGET_SPEED, &PIDTargetSpeedWindow);
}

void SpeedPIDKpSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_SPEED_PID_KP, &SpeedPIDKpWindow);
}

void SpeedPIDKiSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_SPEED_PID_KI, &SpeedPIDKiWindow);
}

void SpeedPIDKdSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_SPEED_PID_KD, &SpeedPIDKdWindow);
}

void PIDTargetRevsSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_PID_TARGET_REVS, &PIDTargetRevsWindow);
}

void PosPIDKpSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_POS_PID_KP, &PosPIDKpWindow);
}

void PosPIDKiSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_POS_PID_KI, &PosPIDKiWindow);
}

void PosPIDKdSettingWindow(void){
	MotorConfigWindowBegin(MOTOR_UI_FIELD_POS_PID_KD, &PosPIDKdWindow);
}

/**
 * @brief Show overcurrent fault popup window
 */
void ShowOvercurrentFaultPopup(void){
	OLED_UI_CreateWindow(&OvercurrentFaultWindow);
}

/**
 * @brief Show motor restart popup window
 */
void ShowMotorRestartPopup(void){
	OLED_UI_CreateWindow(&MotorRestartWindow);
}

/**
 * @brief Show max restart attempts reached popup
 * 
 * @details Shows a persistent popup that instructs user to manually restart the system
 */
void ShowMaxAttemptsReachedPopup(void){
	// Show persistent restart instruction window
	OLED_UI_CreateWindow(&SystemRestartWindow);
}

/**
 * @brief User decision callback - Retry motor start
 */
void UserDecisionRetryMotor(void){
	motor_handle_user_decision(1); // 1 = retry
	OLED_UI_Back(); // Return to previous menu
}

/**
 * @brief User decision callback - Cancel and disable motor
 */
void UserDecisionCancelMotor(void){
	motor_handle_user_decision(0); // 0 = cancel
	OLED_UI_Back(); // Return to previous menu
}

/**
 * @brief PWM Control submenu callback - Apply PWM motor control when entering submenu
 * 
 * @details This function is called when entering the PWM Control submenu.
 *          It configures the motor for PWM control mode and applies current settings.
 */
void PWMControlMenuCallback(void)
{
    SEGGER_RTT_printf(0, "UI: Entering PWM Control submenu\r\n");
    
    (void)motor_ui_set_control_mode(0U);
    
    /* Sync UI variables from current motor config */
    motor_ui_update_from_config();
    
    /* Apply PWM configuration if motor is enabled */
    if (motor_config.output_source > 0) {
        SEGGER_RTT_printf(0, "UI: Applying PWM control - Source: %d, Freq: %.1fHz, Duty: %.1f%%\r\n",
                         motor_config.output_source, motor_config.pwm_frequency, motor_config.pwm_duty_cycle);
        motor_apply_config();
    } else {
        SEGGER_RTT_printf(0, "UI: Motor disabled, PWM mode set but not applied\r\n");
    }
    
    /* Save updated control mode to flash */
    //motor_config_save_to_flash();
}

/**
 * @brief PID Speed Control submenu callback - Apply PID control when entering submenu
 * 
 * @details This function is called when entering the PID Speed Control submenu.
 *          It configures the motor for PID speed control mode and applies current settings.
 */
void PIDSpeedControlMenuCallback(void)
{
    SEGGER_RTT_printf(0, "UI: Entering PID Speed Control submenu\r\n");
    
    (void)motor_ui_set_control_mode(MOTOR_CONTROL_MODE_PID_SPEED);
    
    /* Sync UI variables from current motor config */
    motor_ui_update_from_config();
    
    /* Log PID settings */
    SEGGER_RTT_printf(0, "UI: PID speed settings - Target Speed: %.1f%%, Max RPM: %.0f\r\n",
                     motor_config.pid_target_speed_percent, motor_config.motor_max_rpm);
    
    /* Apply PID configuration if motor is enabled */
    if (motor_config.output_source > 0) {
        SEGGER_RTT_printf(0, "UI: Applying PID speed control\r\n");
        motor_apply_config();
    } else {
        SEGGER_RTT_printf(0, "UI: Motor disabled, PID speed mode set but not applied\r\n");
    }
}

/**
 * @brief PID Position Control submenu callback - Apply PID distance control when entering submenu
 */
void PIDPositionControlMenuCallback(void)
{
    SEGGER_RTT_printf(0, "UI: Entering PID Position Control submenu\r\n");
    
    (void)motor_ui_set_control_mode(MOTOR_CONTROL_MODE_PID_POSITION);
    
    /* Sync UI variables from current motor config */
    motor_ui_update_from_config();
    
    /* Log PID position settings */
    SEGGER_RTT_printf(0, "UI: PID position settings - Target Revs: %.2f\r\n",
                     motor_config.pid_target_revolutions);
    
    /* Apply PID configuration if motor is enabled */
    if (motor_config.output_source > 0) {
        SEGGER_RTT_printf(0, "UI: Applying PID position control\r\n");
        motor_apply_config();
    } else {
        SEGGER_RTT_printf(0, "UI: Motor disabled, PID position mode set but not applied\r\n");
    }
}

/** @brief Main menu items (tiles): top-level navigation. */
MenuItem MainMenuItems[] = {
	{.General_item_text = "Motor Settings",.General_callback = NULL,.General_SubMenuPage = &MotorMenuPage,.Tiles_Icon = Image_motor},
	{.General_item_text = "Overcurrent Protection",.General_callback = NULL,.General_SubMenuPage = &ProtectionMenuPage,.Tiles_Icon = Image_protection},
	{.General_item_text = "Device Info",.General_callback = NULL,.General_SubMenuPage = &DeviceInfoMenuPage,.Tiles_Icon = Image_device_info},

	{.General_item_text = NULL},/* Last item's General_item_text is NULL, marking it as the array terminator */
};

/** @brief Motor Settings submenu items (tiles). */
MenuItem MotorMenuItems[] = {
	{.General_item_text = "Output Source",.General_callback = NULL,.General_SubMenuPage = &OutputSourceMenuPage,.Tiles_Icon = Image_output_source},
	{.General_item_text = "PWM Control",.General_callback = NULL,.General_SubMenuPage = &PWMControlMenuPage,.Tiles_Icon = Image_pwm_control},
	{.General_item_text = "PID Speed Control",.General_callback = NULL,.General_SubMenuPage = &PIDControlMenuPage,.Tiles_Icon = Image_pid_control},
	{.General_item_text = "PID Position",.General_callback = NULL,.General_SubMenuPage = &PIDPositionMenuPage,.Tiles_Icon = Image_pid_control},
	
	{.General_item_text = NULL}, // Terminator
};

/** @brief Output source selection menu items (Disabled / STM32 / FPGA). */
MenuItem OutputSourceMenuItems[] = {
	{.General_item_text = "Disabled",.General_callback = SetOutputSourceDisabled,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "STM32",.General_callback = SetOutputSourceSTM32,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "FPGA",.General_callback = SetOutputSourceFPGA,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},
};

/** @brief PWM Control submenu items. */
MenuItem PWMControlMenuItems[] = {
	{.General_item_text = "PWM Frequency",.General_callback = PWMFrequencySettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pwm_frequency_khz},
	{.General_item_text = "PWM Duty",.General_callback = PWMDutySettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pwm_duty_percent},
	{.General_item_text = "Motor Direction",.General_callback = NULL,.General_SubMenuPage = &MotorDirectionMenuPage,.List_BoolRadioBox = NULL},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},
};

/** @brief PID Speed Control submenu items. */
MenuItem PIDControlMenuItems[] = {
	{.General_item_text = "PID Curve",.General_callback = NULL,.General_SubMenuPage = &PIDSpeedCurvePage,.List_BoolRadioBox = NULL},
	{.General_item_text = "Target Speed %",.General_callback = PIDTargetSpeedSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pid_target_speed_percent},
	{.General_item_text = "Speed Kp",.General_callback = SpeedPIDKpSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.speed_pid_kp},
	{.General_item_text = "Speed Ki",.General_callback = SpeedPIDKiSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.speed_pid_ki},
	{.General_item_text = "Speed Kd",.General_callback = SpeedPIDKdSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.speed_pid_kd},
	{.General_item_text = "Motor Direction",.General_callback = NULL,.General_SubMenuPage = &PIDDirectionMenuPage,.List_BoolRadioBox = NULL},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},
};

/** @brief PID Position (Distance) Control submenu items. */
MenuItem PIDPositionMenuItems[] = {
	{.General_item_text = "PID Curve",.General_callback = NULL,.General_SubMenuPage = &PIDPositionCurvePage,.List_BoolRadioBox = NULL},
	{.General_item_text = "Target Revs",.General_callback = PIDTargetRevsSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pid_target_revolutions},
	{.General_item_text = "Pos Kp",.General_callback = PosPIDKpSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pos_pid_kp},
	{.General_item_text = "Pos Ki",.General_callback = PosPIDKiSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pos_pid_ki},
	{.General_item_text = "Pos Kd",.General_callback = PosPIDKdSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_FloatBox = &motor_ui_model.pos_pid_kd},
	{.General_item_text = "Motor Direction",.General_callback = NULL,.General_SubMenuPage = &PIDPosDirectionMenuPage,.List_BoolRadioBox = NULL},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},
};

/** @brief Minimal header item for full-screen PID curve view (Enter or Back returns). */
MenuItem PIDCurveMenuItems[] = {
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},
};

/** @brief Motor direction selection menu items (shared by PWM and PID direction submenus). */
MenuItem MotorDirectionMenuItems[] = {
	{.General_item_text = "Clockwise",.General_callback = SetDirectionClockwise,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "Counter-clockwise",.General_callback = SetDirectionCounterclockwise,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},
};

/** @brief Overcurrent Protection submenu items. */
MenuItem ProtectionMenuItems[] = {
	{.General_item_text = "Protection Enable",.General_callback = ProtectionSaveCallback,.General_SubMenuPage = NULL,.List_BoolRadioBox = &motor_ui_model.overcurrent_protection},
	{.General_item_text = "Auto Restart",.General_callback = ProtectionSaveCallback,.General_SubMenuPage = NULL,.List_BoolRadioBox = &motor_ui_model.auto_restart},
	{.General_item_text = "Restart Delay",.General_callback = RestartDelaySettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_IntBox = &motor_ui_model.restart_delay_ms},
	{.General_item_text = "Max Attempts",.General_callback = MaxRestartAttemptsSettingWindow,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL,.List_IntBox = &motor_ui_model.max_restart_attempts},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL}, // Terminator
};

/** @brief Device Info submenu items (static hardware/build info, read-only). */
MenuItem DeviceInfoMenuItems[] = {
        {.General_item_text = "-[Author:]",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
        {.General_item_text = " Haoyi Chen",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "-[MCU:]",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = " STM32F407VGT6",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = " RAM:192",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = " ROM:1024KB",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "-[Display:]",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = " SSD1309 128x64 OLED",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
        {.General_item_text = " Motor Drive Chip ",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
        {.General_item_text = " TB6612FNG",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "-[Current Detect:]",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = " INA 169",.General_callback = NULL,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},
	{.General_item_text = "[Back]",.General_callback = OLED_UI_Back,.General_SubMenuPage = NULL,.List_BoolRadioBox = NULL},

	{.General_item_text = NULL},/* Last item's General_item_text is NULL, marking it as the array terminator */
};

/** @brief Root menu page (tiles): Motor Settings / Overcurrent Protection / Device Info. */
MenuPage MainMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_TILES,  		 // Tiles menu type
	.General_CursorStyle = NOT_SHOW,			 // Cursor type
	.General_FontSize = OLED_UI_FONT_16,			// Font size
	.General_ParentMenuPage = NULL,				// Root menu, so no parent
	.General_LineSpace = 5,						// Tile spacing in pixels (gap between tiles)
	.General_MoveStyle = PID_CURVE,				// Movement animation style
	.General_MovingSpeed = SPEED,					// Animation speed (tune to taste)
	.General_ShowAuxiliaryFunction = NULL,		 // Auxiliary display function
	.General_MenuItems = MainMenuItems,			// Menu items array

	// Special properties for tiles menu type
	.Tiles_ScreenHeight = 64,					// Screen height
	.Tiles_ScreenWidth = 128,						// Screen width
	.Tiles_TileWidth = 32,						 // Tile width
	.Tiles_TileHeight = 32,						 // Tile height
};

/** @brief Motor Settings menu page (tiles): Output Source / PWM Control / PID Speed Control. */
MenuPage MotorMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_TILES,  		// Tiles menu type
	.General_CursorStyle = NOT_SHOW,			// Cursor type
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &MainMenuPage,	// Parent menu is main menu
	.General_LineSpace = 5,						// Tile spacing in pixels
	.General_MoveStyle = PID_CURVE,				// Movement animation style
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = NULL,		// Auxiliary display function
	.General_MenuItems = MotorMenuItems,		// Menu items array

	// Special properties for tiles menu type
	.Tiles_ScreenHeight = 64,					// Screen height
	.Tiles_ScreenWidth = 128,					// Screen width
	.Tiles_TileWidth = 32,						// Tile width
	.Tiles_TileHeight = 32,						// Tile height
};

/** @brief PWM Control menu page (list). */
MenuPage PWMControlMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		// List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	// Cursor style
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &MotorMenuPage,	// Parent menu is motor menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = NULL,		// Auxiliary display function
	.General_OnEnter = PWMControlMenuCallback,
	.General_MenuItems = PWMControlMenuItems,	// Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			// List display area
	.List_IfDrawFrame = false,					// Whether to draw frame
	.List_IfDrawLinePerfix = true,				// Whether to draw line prefix
	.List_StartPointX = 4,                      // List start X coordinate
	.List_StartPointY = 2,                      // List start Y coordinate
};

/** @brief PID Speed Control menu page (top list + bottom live PID curve). */
MenuPage PIDControlMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		// List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	// Cursor style
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &MotorMenuPage,	// Parent menu is motor menu
	.General_LineSpace = 2,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = DrawPIDSpeedCurveInline,
	.General_OnEnter = PIDSpeedControlMenuCallback,
	.General_MenuItems = PIDControlMenuItems,	// Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 28},			// Top area for 2 list items
	.List_IfDrawFrame = false,					// Whether to draw frame
	.List_IfDrawLinePerfix = true,				// Whether to draw line prefix
	.List_StartPointX = 4,                      // List start X coordinate
	.List_StartPointY = 1,                      // List start Y coordinate
};

/** @brief PID Position (Distance) Control menu page (top list + bottom live PID curve). */
MenuPage PIDPositionMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		// List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	// Cursor style
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &MotorMenuPage,	// Parent menu is motor menu
	.General_LineSpace = 2,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = DrawPIDPositionCurveInline,
	.General_OnEnter = PIDPositionControlMenuCallback,
	.General_MenuItems = PIDPositionMenuItems,	// Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 28},			// Top area for 2 list items
	.List_IfDrawFrame = false,					// Whether to draw frame
	.List_IfDrawLinePerfix = true,				// Whether to draw line prefix
	.List_StartPointX = 4,                      // List start X coordinate
	.List_StartPointY = 1,                      // List start Y coordinate
};

/** @brief Full-screen PID Speed curve view. */
MenuPage PIDSpeedCurvePage = {
	.General_MenuType = MENU_TYPE_LIST,
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,
	.General_FontSize = OLED_UI_FONT_8,
	.General_ParentMenuPage = &PIDControlMenuPage,
	.General_LineSpace = 1,
	.General_MoveStyle = UNLINEAR,
	.General_MovingSpeed = SPEED,
	.General_ShowAuxiliaryFunction = DrawPIDSpeedCurveFull,
	.General_MenuItems = PIDCurveMenuItems,

	.List_MenuArea = {0, 0, 128, 11},
	.List_IfDrawFrame = false,
	.List_IfDrawLinePerfix = false,
	.List_StartPointX = 2,
	.List_StartPointY = 1,
};

/** @brief Full-screen PID Position curve view. */
MenuPage PIDPositionCurvePage = {
	.General_MenuType = MENU_TYPE_LIST,
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,
	.General_FontSize = OLED_UI_FONT_8,
	.General_ParentMenuPage = &PIDPositionMenuPage,
	.General_LineSpace = 1,
	.General_MoveStyle = UNLINEAR,
	.General_MovingSpeed = SPEED,
	.General_ShowAuxiliaryFunction = DrawPIDPositionCurveFull,
	.General_MenuItems = PIDCurveMenuItems,

	.List_MenuArea = {0, 0, 128, 11},
	.List_IfDrawFrame = false,
	.List_IfDrawLinePerfix = false,
	.List_StartPointX = 2,
	.List_StartPointY = 1,
};

/** @brief Overcurrent Protection menu page (list). */
MenuPage ProtectionMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		 // List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	 // Cursor style
	.General_FontSize = OLED_UI_FONT_12,			// Font size
	.General_ParentMenuPage = &MainMenuPage,		 // Parent menu is main menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,					// Animation speed (tune to taste)
	.General_ShowAuxiliaryFunction = NULL,		 // Auxiliary display function
	.General_MenuItems = ProtectionMenuItems,		 // Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			 // List display area
	.List_IfDrawFrame = false,					 // Whether to draw frame
	.List_IfDrawLinePerfix = true,				 // Whether to draw line prefix
	.List_StartPointX = 4,                        // List start X coordinate
	.List_StartPointY = 2,                        // List start Y coordinate
};

/** @brief Device Info menu page (list, read-only entries). */
MenuPage DeviceInfoMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		 // List menu type
	.General_CursorStyle = REVERSE_BLOCK,	 // Cursor style
	.General_FontSize = OLED_UI_FONT_12,			// Font size
	.General_ParentMenuPage = &MainMenuPage,		 // Parent menu is main menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,					// Animation speed (tune to taste)
	.General_ShowAuxiliaryFunction = NULL,		 // Auxiliary display function
	.General_MenuItems = DeviceInfoMenuItems,		 // Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			 // List display area
	.List_IfDrawFrame = false,					 // Whether to draw frame
	.List_IfDrawLinePerfix = false,				 // Whether to draw line prefix
	.List_StartPointX = 4,                        // List start X coordinate
	.List_StartPointY = 2,                        // List start Y coordinate
};

/** @brief Output Source selection menu page (list, under Motor Settings). */
MenuPage OutputSourceMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		 // List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	 // Cursor style
	.General_FontSize = OLED_UI_FONT_12,			// Font size
	.General_ParentMenuPage = &MotorMenuPage,		 // Parent menu is motor menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,					// Animation speed (tune to taste)
	.General_ShowAuxiliaryFunction = NULL,		 // Auxiliary display function
	.General_MenuItems = OutputSourceMenuItems,		 // Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			 // List display area
	.List_IfDrawFrame = false,					 // Whether to draw frame
	.List_IfDrawLinePerfix = false,				 // Whether to draw line prefix
	.List_StartPointX = 4,                        // List start X coordinate
	.List_StartPointY = 2,                        // List start Y coordinate
};

/** @brief Motor direction selection menu page, reached from PWM Control. */
MenuPage MotorDirectionMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		// List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	// Round rectangle cursor
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &PWMControlMenuPage,	// Parent is PWM control menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = NULL,		// Auxiliary display function
	.General_MenuItems = MotorDirectionMenuItems,	// Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			// List display area
	.List_IfDrawFrame = false,					// Whether to draw frame
	.List_IfDrawLinePerfix = false,				// Whether to draw line prefix
	.List_StartPointX = 4,                      // List start X coordinate
	.List_StartPointY = 2,                      // List start Y coordinate
};

/** @brief Motor direction selection menu page, reached from PID Speed Control. */
MenuPage PIDDirectionMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		// List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	// Round rectangle cursor
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &PIDControlMenuPage,	// Parent is PID control menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = NULL,		// Auxiliary display function
	.General_MenuItems = MotorDirectionMenuItems,	// Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			// List display area
	.List_IfDrawFrame = false,					// Whether to draw frame
	.List_IfDrawLinePerfix = false,				// Whether to draw line prefix
	.List_StartPointX = 4,                      // List start X coordinate
	.List_StartPointY = 2,                      // List start Y coordinate
};

/** @brief Motor direction selection menu page, reached from PID Position Control. */
MenuPage PIDPosDirectionMenuPage = {
	// Common properties, required
	.General_MenuType = MENU_TYPE_LIST,  		// List menu type
	.General_CursorStyle = REVERSE_ROUNDRECTANGLE,	// Round rectangle cursor
	.General_FontSize = OLED_UI_FONT_12,		// Font size
	.General_ParentMenuPage = &PIDPositionMenuPage,	// Parent is PID position menu
	.General_LineSpace = 4,						// Line spacing in pixels
	.General_MoveStyle = UNLINEAR,				// Non-linear animation
	.General_MovingSpeed = SPEED,				// Animation speed
	.General_ShowAuxiliaryFunction = NULL,		// Auxiliary display function
	.General_MenuItems = MotorDirectionMenuItems,	// Menu items array

	// Special properties for list menu type
	.List_MenuArea = {0, 0, 128, 64},			// List display area
	.List_IfDrawFrame = false,					// Whether to draw frame
	.List_IfDrawLinePerfix = false,				// Whether to draw line prefix
	.List_StartPointX = 4,                      // List start X coordinate
	.List_StartPointY = 2,                      // List start Y coordinate
};
