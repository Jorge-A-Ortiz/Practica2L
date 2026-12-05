/*
 * Copyright 2019 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "board.h"
#include "fsl_port.h"
#include "app.h"
#include "peripherals.h"
#include "hcsr04.h"
#include "adc_threshold.h"
#include "distance_dac.h"
#include "p3t1755.h"
#include "keypad.h"
#include "manual_angle.h"
#include "stepper.h"
#include "calibration_store.h"
#include "sonarstep_protocol.h"
#include "lcd.h"
#include "non_blocking_uart_rx.h"
#include "non_blocking_uart_tx.h"

#include <stddef.h>
#include <stdint.h>

#define WELCOME_DURATION_MS 1000U
#define CALIBRATION_SETUP_MS 15000U
#define SONAR_MANUAL_PERIOD_MS 65U
#define SONAR_PERIOD_MS 100U
#define SCAN_STEP_DEG 5U
#define NO_ECHO_FAULT_COUNT 5U
#define FAULT_LED_TOGGLE_MS 500U

typedef enum
{
    kSonarStep_Startup,
    kSonarStep_Manual,
    kSonarStep_Scan,
    kSonarStep_Alarm,
    kSonarStep_Fault,
} sonarstep_mode_t;

typedef enum
{
    kScanMoving,
    kScanMeasuring,
    kScanComplete,
    kScanRequestOne,
    kScanMeasuringOnce,
} scan_phase_t;

typedef struct
{
    sonarstep_mode_t mode;
    scan_phase_t scan_phase;
    uint32_t scan_angle_deg;
    uint8_t consecutive_no_echoes;
    uint32_t last_fault_blink;
    float temperature_c;
    bool temperature_warning;
    bool alarm_has_triggered;
    uint16_t alarm_distance_mm;
} sonarstep_state_t;

static volatile uint32_t s_tick_ms;
static uint8_t s_ctimerSubMs;

static void AppendChar(char *buffer, size_t capacity, size_t *length, char value)
{
    if ((*length + 1U) < capacity)
    {
        buffer[(*length)++] = value;
        buffer[*length] = '\0';
    }
}

static void AppendText(char *buffer, size_t capacity, size_t *length, const char *text)
{
    while (*text != '\0')
    {
        AppendChar(buffer, capacity, length, *text++);
    }
}

static void AppendUnsigned(char *buffer, size_t capacity, size_t *length, uint32_t value)
{
    char digits[10];
    size_t count = 0U;
    do
    {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while ((value != 0U) && (count < sizeof(digits)));

    while (count > 0U)
    {
        AppendChar(buffer, capacity, length, digits[--count]);
    }
}

static void AppendTenths(char *buffer, size_t capacity, size_t *length, uint32_t tenths)
{
    AppendUnsigned(buffer, capacity, length, tenths / 10U);
    AppendChar(buffer, capacity, length, '.');
    AppendUnsigned(buffer, capacity, length, tenths % 10U);
}

static void AppendCelsiusTenths(char *buffer, size_t capacity, size_t *length, float temperature_c)
{
    const bool negative = temperature_c < 0.0f;
    const uint32_t tenths = (uint32_t)((negative ? -temperature_c : temperature_c) * 10.0f + 0.5f);
    if (negative && tenths != 0U)
    {
        AppendChar(buffer, capacity, length, '-');
    }
    AppendTenths(buffer, capacity, length, tenths);
}

static void UpdateTemperature(sonarstep_state_t *state, uint32_t now_ms)
{
    status_t status;
    if (P3T1755_Poll(now_ms, &state->temperature_c, &status))
    {
        state->temperature_warning = status != kStatus_Success;
        if (state->temperature_warning)
        {
            state->temperature_c = 20.0f;
            (void)non_blocking_printf("AVISO:I2C;20C\r\n");
        }
    }
}

static void PublishMeasurementCsv(uint32_t trigger_ms, uint32_t angle_deg, uint16_t distance_mm,
                                  float temperature_c)
{
    char message[48] = "D,";
    size_t length = 2U;
    AppendUnsigned(message, sizeof(message), &length, trigger_ms);
    AppendChar(message, sizeof(message), &length, ',');
    AppendTenths(message, sizeof(message), &length, angle_deg * 10U);
    AppendChar(message, sizeof(message), &length, ',');
    if (distance_mm != 0U)
    {
        AppendTenths(message, sizeof(message), &length, distance_mm);
    }
    else
    {
        AppendText(message, sizeof(message), &length, "---");
    }
    AppendChar(message, sizeof(message), &length, ',');
    AppendCelsiusTenths(message, sizeof(message), &length, temperature_c);
    AppendText(message, sizeof(message), &length, "\r\n");
    (void)non_blocking_printf(message);
}

static void ShowMeasurementOnLcd(uint32_t angle_deg, uint16_t distance_mm, float temperature_c,
                                 bool in_fault)
{
    char line1[17] = "T:";
    char line2[17] = "D:";
    size_t length = 2U;
    const bool negative = temperature_c < 0.0f;
    const uint32_t hundredths =
        (uint32_t)((negative ? -temperature_c : temperature_c) * 100.0f + 0.5f);

    AppendChar(line1, sizeof(line1), &length, negative ? '-' : '+');
    AppendTenths(line1, sizeof(line1), &length, hundredths / 10U);
    AppendUnsigned(line1, sizeof(line1), &length, hundredths % 10U);
    /* HD44780 A00 character ROM uses a single byte for the degree sign. */
    AppendChar(line1, sizeof(line1), &length, (char)0xDF);
    AppendChar(line1, sizeof(line1), &length, 'C');

    length = 2U;
    if (distance_mm != 0U)
    {
        AppendTenths(line2, sizeof(line2), &length, distance_mm);
        AppendText(line2, sizeof(line2), &length, "cm");
    }
    else
    {
        AppendText(line2, sizeof(line2), &length, "---.-cm");
    }
    AppendText(line2, sizeof(line2), &length, " A:");
    AppendUnsigned(line2, sizeof(line2), &length, angle_deg);
    AppendChar(line2, sizeof(line2), &length, (char)0xDF);
    (void)LCD_QueueLines(in_fault ? "FALLA" : line1, line2);
}

static void SetAlarmOutput(bool active)
{
    if (active == DistanceDac_IsToneMode())
    {
        return;
    }
    DistanceDac_SetToneMode(active);
    (void)non_blocking_printf(active ? "ALARMA ACTIVA\r\n" : "ALARMA INACTIVA\r\n");
}

static void UpdateIndicators(sonarstep_state_t *state, uint32_t now)
{
    if (state->mode == kSonarStep_Fault)
    {
        if ((now - state->last_fault_blink) >= FAULT_LED_TOGGLE_MS)
        {
            LED_RED_TOGGLE();
            state->last_fault_blink = now;
        }
        return;
    }

    const bool alarm = DistanceDac_IsToneMode();
    const bool warning = state->temperature_warning || state->consecutive_no_echoes != 0U;
    GPIO_PinWrite(BOARD_LED_GREEN_GPIO, BOARD_LED_GREEN_GPIO_PIN, alarm ? LOGIC_LED_OFF : LOGIC_LED_ON);
    GPIO_PinWrite(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, alarm || warning ? LOGIC_LED_ON : LOGIC_LED_OFF);
}

static void EnterFault(sonarstep_state_t *state, uint32_t now, bool lcd_ready, const char *message)
{
    Stepper_StopForFault();
    ManualAngle_Cancel();
    state->mode = kSonarStep_Fault;
    SetAlarmOutput(false);
    state->last_fault_blink = now;
    LED_GREEN_OFF();
    LED_RED_ON();
    if (lcd_ready)
    {
        (void)LCD_QueueLines("FALLA", "");
    }
    (void)non_blocking_printf(message);
}

static bool RecoverManual(sonarstep_state_t *state)
{
    if (state->mode != kSonarStep_Fault)
    {
        return true;
    }
    if (!Stepper_ClearFault())
    {
        return false;
    }

    state->consecutive_no_echoes = 0U;
    state->mode = kSonarStep_Manual;
    LED_RED_OFF();
    return true;
}

static bool SelectManual(sonarstep_state_t *state)
{
    if (state->mode == kSonarStep_Fault)
    {
        return false;
    }
    if (state->mode == kSonarStep_Scan)
    {
        Stepper_Stop();
    }
    SetAlarmOutput(false);
    state->mode = kSonarStep_Manual;
    return true;
}

static bool SelectAlarm(sonarstep_state_t *state)
{
    if (state->mode == kSonarStep_Fault || Stepper_IsFaultStopped())
    {
        return false;
    }
    if (state->mode != kSonarStep_Alarm)
    {
        Stepper_Stop();
        ManualAngle_Cancel();
        state->alarm_has_triggered = false;
        state->alarm_distance_mm = 0U;
        state->mode = kSonarStep_Alarm;
    }
    return true;
}

static bool StartScan(sonarstep_state_t *state)
{
    if (state->mode == kSonarStep_Fault ||
        (state->mode == kSonarStep_Scan && state->scan_phase != kScanComplete) ||
        !Stepper_Goto(0U))
    {
        return false;
    }

    ManualAngle_Cancel();
    SetAlarmOutput(false);
    state->mode = kSonarStep_Scan;
    state->scan_phase = kScanMoving;
    state->scan_angle_deg = 0U;
    return true;
}

static void FinishScanPoint(sonarstep_state_t *state)
{
    if (state->scan_angle_deg == STEPPER_MAX_ANGLE_DEGREES)
    {
        state->scan_phase = kScanComplete;
        (void)non_blocking_printf("FIN BARRIDO\r\n");
        return;
    }

    const uint32_t next_angle = state->scan_angle_deg + SCAN_STEP_DEG;
    if (Stepper_GotoScanPoint(next_angle))
    {
        state->scan_angle_deg = next_angle;
        state->scan_phase = kScanMoving;
    }
}

static void ReplyTemperature(sonarstep_state_t *state)
{
    char response[48] = "OK\r\nTEMP,";
    size_t length = sizeof("OK\r\nTEMP,") - 1U;
    AppendCelsiusTenths(response, sizeof(response), &length, state->temperature_c);
    AppendChar(response, sizeof(response), &length, ',');
    const uint32_t speed_tenths = (uint32_t)(SonarStep_SoundSpeedMps(state->temperature_c) * 10.0f + 0.5f);
    AppendTenths(response, sizeof(response), &length, speed_tenths);
    AppendText(response, sizeof(response), &length, "\r\n");
    (void)non_blocking_printf(response);
}

static void ReplyStatus(sonarstep_state_t *state)
{
    const char *mode = "MANUAL";
    if (state->mode == kSonarStep_Scan)
    {
        mode = "BARRIDO";
    }
    else if (state->mode == kSonarStep_Alarm)
    {
        mode = "ALARMA";
    }
    else if (state->mode == kSonarStep_Fault)
    {
        mode = "FALLA";
    }
    char response[64] = "OK\r\nSTATUS,";
    size_t length = sizeof("OK\r\nSTATUS,") - 1U;
    AppendText(response, sizeof(response), &length, mode);
    AppendChar(response, sizeof(response), &length, ',');
    AppendTenths(response, sizeof(response), &length, Stepper_GetAngleDegrees() * 10U);
    AppendChar(response, sizeof(response), &length, ',');
    AppendUnsigned(response, sizeof(response), &length, ADCThreshold_GetLatest());
    AppendChar(response, sizeof(response), &length, ',');
    AppendCelsiusTenths(response, sizeof(response), &length, state->temperature_c);
    AppendText(response, sizeof(response), &length, "\r\n");
    (void)non_blocking_printf(response);
}

static void ReplyCalibration(void)
{
    char response[32] = "OK\r\nCAL,";
    size_t length = sizeof("OK\r\nCAL,") - 1U;
    AppendUnsigned(response, sizeof(response), &length, Stepper_GetStepsPerRevolution());
    AppendText(response, sizeof(response), &length, "\r\n");
    (void)non_blocking_printf(response);
}

static bool SaveStartupCalibration(sonarstep_command_t command)
{
    if (!command.valid || Stepper_IsFaultStopped())
    {
        (void)non_blocking_printf("ERR 2\r\n");
        return false;
    }
    if (CalibrationStore_SaveSteps(command.argument) != kStatus_Success)
    {
        (void)non_blocking_printf("ERR 2\r\nAVISO:FLASH\r\n");
        return false;
    }

    (void)Stepper_SetStepsPerRevolution(command.argument);
    (void)non_blocking_printf("OK\r\nCAL GUARDADA\r\n");
    return true;
}

static void HandleUartCommand(sonarstep_command_t command, sonarstep_state_t *state)
{
    switch (command.kind)
    {
        case kSonarCommandReset:
            (void)non_blocking_printf(RecoverManual(state) ? "OK\r\n" : "ERR 2\r\n");
            break;
        case kSonarCommandManual:
            (void)non_blocking_printf(SelectManual(state) ? "OK\r\n" : "ERR 2\r\n");
            break;
        case kSonarCommandScan:
            (void)non_blocking_printf(StartScan(state) ? "OK\r\n" : "ERR 2\r\n");
            break;
        case kSonarCommandAlarm:
            (void)non_blocking_printf(SelectAlarm(state) ? "OK\r\n" : "ERR 2\r\n");
            break;
        case kSonarCommandMeasure:
            /* A running mode already produces the next fresh CSV measurement. */
            if (state->mode == kSonarStep_Scan && state->scan_phase == kScanComplete)
            {
                state->scan_phase = kScanRequestOne;
            }
            (void)non_blocking_printf("OK\r\n");
            break;
        case kSonarCommandTemperature:
            ReplyTemperature(state);
            break;
        case kSonarCommandStatus:
            ReplyStatus(state);
            break;
        case kSonarCommandStop:
            Stepper_Stop();
            ManualAngle_Cancel();
            if (state->mode == kSonarStep_Scan)
            {
                state->scan_phase = kScanComplete;
            }
            (void)non_blocking_printf("OK\r\n");
            break;
        case kSonarCommandGoto:
        {
            const bool accepted = command.valid && state->mode == kSonarStep_Manual &&
                                  Stepper_Goto(command.argument);
            (void)non_blocking_printf(accepted ? "OK\r\n" : "ERR 2\r\n");
            break;
        }
        case kSonarCommandCalibrationGet:
            ReplyCalibration();
            break;
        case kSonarCommandCalibrationSave:
            (void)non_blocking_printf("ERR 2\r\nCAL: SOLO EN ARRANQUE\r\n");
            break;
        case kSonarCommandUnknown:
        default:
            (void)non_blocking_printf("ERR 1\r\n");
            break;
    }
}

void CTIMER0_TimebaseCB(uint32_t flags)
{
    if ((flags & kCTIMER_Match0Flag) != 0U)
    {
        DistanceDac_Tick();
        if (++s_ctimerSubMs >= 8U)
        {
            s_ctimerSubMs = 0U;
            ++s_tick_ms;
            Stepper_Tick();
        }
    }
}

int main(void)
{
    BOARD_InitHardware();
    /* SW3 is an ISP button. ALARMA owns tone selection at runtime. */
    GPIO_SetPinInterruptConfig(BOARD_SW3_GPIO, BOARD_SW3_GPIO_PIN, kGPIO_InterruptStatusFlagDisabled);
    LED_RED_OFF();
    /* The motor starts at step zero, using its physical startup position. */
    Stepper_Init();
    const status_t calibrationStatus = CalibrationStore_Init();
    uint32_t savedSteps;
    if (calibrationStatus == kStatus_Success && CalibrationStore_LoadSteps(&savedSteps))
    {
        (void)Stepper_SetStepsPerRevolution(savedSteps);
    }
    if (!non_blocking_uart_init())
    {
        while (1) { }
    }

    Keypad_Init();
    P3T1755_Init();
    Hcsr04_Init();
    ADCThreshold_Init();
    DistanceDac_Init();
    ctimer_match_config_t toneMatch = CTIMER0_Match_0_config;
    toneMatch.matchValue = 124U;
    CTIMER_SetupMatch(CTIMER0_PERIPHERAL, CTIMER0_MATCH_0_CHANNEL, &toneMatch);
    (void)ADCThreshold_Start();
    Stepper_InitEmergencyStop();
    CTIMER_StartTimer(CTIMER0_PERIPHERAL);

    const status_t lcd_status = LCD_Init();
    PORT_SetPinMux(PORT3, BOARD_LED_GREEN_GPIO_PIN, kPORT_MuxAlt0);
    LED_GREEN_INIT(LOGIC_LED_OFF);
    const uint32_t welcome_started = s_tick_ms;
    (void)non_blocking_printf("SonarStep\r\n");
    if (calibrationStatus != kStatus_Success)
    {
        (void)non_blocking_printf("AVISO:FLASH\r\n");
    }
    if (lcd_status != kStatus_Success)
    {
        char message[40] = "LCD: error de inicializacion ";
        size_t length = sizeof("LCD: error de inicializacion ") - 1U;
        AppendUnsigned(message, sizeof(message), &length, (uint32_t)lcd_status);
        AppendText(message, sizeof(message), &length, "\r\n");
        (void)non_blocking_printf(message);
    }
    else
    {
        (void)non_blocking_printf("LCD: OK\r\n");
    }

    sonarstep_state_t state = {.mode = kSonarStep_Startup, .temperature_c = 20.0f};
    uint32_t last_temperature_poll = welcome_started - 1U;
    char received_line[NON_BLOCKING_UART_LINE_MAX];
    uint32_t last_scan = welcome_started;
    uint32_t last_trigger = last_scan;
    uint32_t trigger_angle_deg = 0U;
    uint32_t last_adc_sample = last_scan;
    bool calibrationSetup = false;
    bool calibrationPrompted = false;
    bool deferredCommand = false;

    while (1)
    {
        const uint32_t now = s_tick_ms;
        if (now != last_temperature_poll)
        {
            last_temperature_poll = now;
            UpdateTemperature(&state, now);
        }
        if (state.mode == kSonarStep_Startup)
        {
            const uint32_t elapsed = now - welcome_started;
            if (now != last_scan)
            {
                last_scan = now;
                if (Keypad_Poll(now) == 'D' && elapsed < WELCOME_DURATION_MS)
                {
                    calibrationSetup = true;
                }
            }

            if (!deferredCommand && non_blocking_gets(received_line))
            {
                const sonarstep_command_t command = SonarStep_ParseCommand(received_line);
                if (command.kind == kSonarCommandCalibrationSave)
                {
                    if (SaveStartupCalibration(command))
                    {
                        calibrationSetup = false;
                    }
                }
                else if (calibrationSetup && command.kind == kSonarCommandCalibrationGet)
                {
                    ReplyCalibration();
                }
                else if (calibrationSetup)
                {
                    (void)non_blocking_printf("ERR 2\r\n");
                }
                else
                {
                    deferredCommand = true;
                }
            }

            if (elapsed < WELCOME_DURATION_MS)
            {
                continue;
            }
            if (calibrationSetup && elapsed < CALIBRATION_SETUP_MS && !Stepper_IsFaultStopped())
            {
                if (!calibrationPrompted)
                {
                    (void)non_blocking_printf("CAL: ENVIE CAL SAVE <PASOS>\r\n");
                    if (lcd_status == kStatus_Success)
                    {
                        (void)LCD_QueueLines("CALIBRACION", "CAL SAVE por UART");
                    }
                    calibrationPrompted = true;
                }
                continue;
            }

            state.mode = kSonarStep_Manual;
            last_trigger = now - SONAR_MANUAL_PERIOD_MS;
            (void)non_blocking_printf("Modo: MANUAL\r\n");
            if (lcd_status == kStatus_Success)
            {
                (void)LCD_QueueLines("Modo: MANUAL", "");
            }
        }

        if (state.mode != kSonarStep_Fault && Stepper_IsFaultStopped())
        {
            EnterFault(&state, now, lcd_status == kStatus_Success, "FALLA SW2\r\n");
        }

        if (deferredCommand || non_blocking_gets(received_line))
        {
            deferredCommand = false;
            HandleUartCommand(SonarStep_ParseCommand(received_line), &state);
        }

        if (now != last_scan)
        {
            last_scan = now;
            if ((now - last_adc_sample) >= 50U)
            {
                if (ADCThreshold_Start()) last_adc_sample = now;
            }

            uint32_t echo_us;
            const hcsr04_result_t result = Hcsr04_TakeResult(&echo_us);
            const bool scanning = state.mode == kSonarStep_Scan;
            const bool at_scan_point = scanning && state.scan_phase == kScanMeasuring;
            const bool requested_shot = scanning && state.scan_phase == kScanMeasuringOnce;
            /* Accept only shots started by the current BARRIDO sequence or MEAS request. */
            if (result != kHcsr04_Pending && (!scanning || at_scan_point || requested_shot))
            {
                if (state.mode != kSonarStep_Fault)
                {
                    if (result == kHcsr04_Echo)
                    {
                        state.consecutive_no_echoes = 0U;
                    }
                    else if (++state.consecutive_no_echoes >= NO_ECHO_FAULT_COUNT)
                    {
                        EnterFault(&state, now, lcd_status == kStatus_Success, "FALLA SIN ECO\r\n");
                    }
                }

                const float temperature_c = state.temperature_c;

                const uint16_t distance_mm =
                    result == kHcsr04_Echo ? SonarStep_DistanceMm(echo_us, temperature_c) : 0U;

                (void)DistanceDac_SetSonarDistanceMm(distance_mm);
                if (state.mode == kSonarStep_Alarm && state.alarm_has_triggered && distance_mm != 0U)
                {
                    state.alarm_distance_mm = distance_mm;
                }
                PublishMeasurementCsv(last_trigger, trigger_angle_deg, distance_mm, temperature_c);
                if (lcd_status == kStatus_Success)
                {
                    ShowMeasurementOnLcd(Stepper_GetAngleDegrees(), distance_mm, temperature_c,
                                         state.mode == kSonarStep_Fault);
                }
                if (state.mode == kSonarStep_Scan)
                {
                    if (at_scan_point)
                    {
                        FinishScanPoint(&state);
                    }
                    else if (requested_shot)
                    {
                        state.scan_phase = kScanComplete;
                    }
                }
            }

            if (state.mode == kSonarStep_Alarm && state.alarm_distance_mm != 0U)
            {
                const uint32_t threshold_mm = (uint32_t)ADCThreshold_GetLatest() * 10U;
                SetAlarmOutput(state.alarm_distance_mm < threshold_mm);
            }
            UpdateIndicators(&state, now);

            const uint32_t sonar_period_ms =
                state.mode == kSonarStep_Manual ? SONAR_MANUAL_PERIOD_MS : SONAR_PERIOD_MS;
            if ((now - last_trigger) >= sonar_period_ms &&
                (state.mode != kSonarStep_Scan ||
                 state.scan_phase == kScanRequestOne ||
                 (state.scan_phase == kScanMoving && Stepper_HasReachedTarget())) &&
                Hcsr04_Start())
            {
                last_trigger = now;
                trigger_angle_deg = Stepper_GetAngleDegrees();
                if (state.mode == kSonarStep_Alarm)
                {
                    state.alarm_has_triggered = true;
                }
                else if (state.mode == kSonarStep_Scan)
                {
                    if (state.scan_phase == kScanMoving)
                    {
                        trigger_angle_deg = state.scan_angle_deg;
                        state.scan_phase = kScanMeasuring;
                    }
                    else
                    {
                        state.scan_phase = kScanMeasuringOnce;
                    }
                }
            }

            if (lcd_status == kStatus_Success)
            {
                LCD_Poll();
            }
            const char key = Keypad_Poll(now);
            if (key != '\0')
            {
                if (state.mode == kSonarStep_Fault)
                {
                    if (key == '*' && RecoverManual(&state))
                    {
                        (void)non_blocking_printf("Modo: MANUAL\r\n");
                    }
                }
                else if (key == 'B')
                {
                    if (StartScan(&state))
                    {
                        (void)non_blocking_printf("Modo: BARRIDO\r\n");
                    }
                }
                else if (key == 'C')
                {
                    if (SelectAlarm(&state))
                    {
                        (void)non_blocking_printf("Modo: ALARMA\r\n");
                    }
                }
                else if (key == 'A' || state.mode == kSonarStep_Manual)
                {
                    if (key == 'A')
                    {
                        (void)SelectManual(&state);
                    }
                    ManualAngle_HandleKey(key);
                    char response[4] = {key, '\r', '\n', '\0'};
                    (void)non_blocking_printf(response);
                }
            }
        }
    }
}
