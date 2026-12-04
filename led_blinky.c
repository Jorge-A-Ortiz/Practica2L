/*
 * Copyright 2019 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "board.h"
#include "app.h"
#include "peripherals.h"
#include "hcsr04.h"
#include "adc_threshold.h"
#include "distance_dac.h"
#include "p3t1755.h"
#include "keypad.h"
#include "manual_angle.h"
#include "stepper.h"
#include "lcd.h"
#include "non_blocking_uart_rx.h"
#include "non_blocking_uart_tx.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define WELCOME_DURATION_MS 1000U
#define TELEMETRY_PERIOD_MS 100U
#define DISTANCE_MIN_MM 20U
#define DISTANCE_MAX_MM 4000U

typedef enum
{
    kSonarStep_Startup,
    kSonarStep_Manual,
} sonarstep_mode_t;

static volatile uint32_t s_tick_ms;
static volatile bool s_sw3_pending;
static volatile bool s_sw3_has_irq_time;
static volatile uint32_t s_sw3_last_irq_ms;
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

static void AppendTemperature(char *buffer, size_t capacity, size_t *length, float temperature_c, bool lcd)
{
    const bool negative = temperature_c < 0.0f;
    const uint32_t hundredths =
        (uint32_t)((negative ? -temperature_c : temperature_c) * 100.0f + 0.5f);

    AppendChar(buffer, capacity, length, negative ? '-' : '+');
    AppendUnsigned(buffer, capacity, length, hundredths / 100U);
    AppendChar(buffer, capacity, length, '.');
    if ((hundredths % 100U) < 10U)
    {
        AppendChar(buffer, capacity, length, '0');
    }
    AppendUnsigned(buffer, capacity, length, hundredths % 100U);
    if (lcd)
    {
        /* HD44780 A00 character ROM uses a single byte for the degree sign. */
        AppendChar(buffer, capacity, length, (char)0xDF);
        AppendChar(buffer, capacity, length, 'C');
    }
    else
    {
        /* Preserve the existing UTF-8 UART temperature format. */
        AppendText(buffer, capacity, length, "\xC2\xB0\x43");
    }
}

static void HandleUartCommand(const char *line)
{
    if (strcmp(line, "MODE MAN") == 0)
    {
        (void)non_blocking_printf("OK\r\n");
        return;
    }

    if (strncmp(line, "GOTO", 4U) != 0 || (line[4] != ' ' && line[4] != '\0'))
    {
        (void)non_blocking_printf("ERR 1\r\n");
        return;
    }

    const char *argument = &line[4];
    char *end;
    const long degrees = strtol(argument, &end, 10);
    const bool has_number = end != argument;
    while (*end == ' ')
    {
        ++end;
    }

    const bool valid = has_number && *end == '\0' && degrees >= 0 &&
                       degrees <= (long)STEPPER_MAX_ANGLE_DEGREES && Stepper_Goto((uint32_t)degrees);
    (void)non_blocking_printf(valid ? "OK\r\n" : "ERR 2\r\n");
}

void GPIO0_IRQHandler(void)
{
    const uint32_t flags = GPIO_PortGetInterruptFlags(BOARD_SW3_GPIO);
    GPIO_PortClearInterruptFlags(BOARD_SW3_GPIO, flags & (1UL << BOARD_SW3_GPIO_PIN));
    if ((flags & (1UL << BOARD_SW3_GPIO_PIN)) != 0U)
    {
        const uint32_t nowMs = s_tick_ms;
        if (!s_sw3_has_irq_time || ((nowMs - s_sw3_last_irq_ms) >= 50U))
        {
            s_sw3_last_irq_ms = nowMs;
            s_sw3_has_irq_time = true;
            s_sw3_pending = true;
        }
    }
}
void SysTick_Handler(void)
{
    GPIO_PortToggle(BOARD_LED_GPIO, 1u << BOARD_LED_GPIO_PIN);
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
    /* The motor starts at step zero, using its physical startup position. */
    Stepper_Init();
    if (!non_blocking_uart_init())
    {
        while (1) { }
    }

    Keypad_Init();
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
    const uint32_t welcome_started = s_tick_ms;
    (void)non_blocking_printf("SonarStep\r\n");
    if (lcd_status != kStatus_Success)
    {
        (void)non_blocking_printf("LCD: error de inicializacion\r\n");
    }

    sonarstep_mode_t mode = kSonarStep_Startup;
    char received_line[NON_BLOCKING_UART_LINE_MAX];
    uint32_t last_scan = welcome_started;
    uint32_t last_telemetry = last_scan;
    uint32_t latest_echo_us = 0U;
    uint32_t last_trigger = last_scan;
    uint32_t last_adc_sample = last_scan;
    uint16_t alarm_threshold_cm = ADC_THRESHOLD_MIN_CM;
    hcsr04_result_t latest_sonar_result = kHcsr04_Pending;

    while (1)
    {
        const uint32_t now = s_tick_ms;
        if (mode == kSonarStep_Startup)
        {
            if ((now - welcome_started) < WELCOME_DURATION_MS)
            {
                continue;
            }

            mode = kSonarStep_Manual;
            last_telemetry = now;
            last_trigger = now;
            (void)Hcsr04_Start();
            (void)non_blocking_printf("Modo: MANUAL\r\n");
            if (lcd_status == kStatus_Success)
            {
                (void)LCD_QueueLines("Modo: MANUAL", "");
            }
        }

        if (s_sw3_pending)
        {
            s_sw3_pending = false;
            DistanceDac_ToggleMode();
            (void)non_blocking_printf(DistanceDac_IsToneMode() ? "DAC:tono\r\n" : "DAC:distancia\r\n");
        }

        if (non_blocking_gets(received_line))
        {
            HandleUartCommand(received_line);
        }

        if (now != last_scan)
        {
            last_scan = now;
            if ((now - last_adc_sample) >= 50U)
            {
                if (ADCThreshold_Start()) last_adc_sample = now;
            }
            uint16_t sampled_threshold;
            if (ADCThreshold_Take(&sampled_threshold))
            {
                alarm_threshold_cm = sampled_threshold;
            }

            uint32_t echo_us;
            const hcsr04_result_t result = Hcsr04_TakeResult(&echo_us);
            if (result == kHcsr04_Echo)
            {
                latest_sonar_result = result;
                latest_echo_us = echo_us;
            }
            else if (result == kHcsr04_NoEcho)
            {
                latest_sonar_result = result;
            }

            if ((now - last_trigger) >= TELEMETRY_PERIOD_MS && Hcsr04_Start())
            {
                last_trigger = now;
            }

            if ((now - last_telemetry) >= TELEMETRY_PERIOD_MS)
            {
                last_telemetry = now;
                float temperature_c;
                const bool i2c_failed = P3T1755_ReadCelsius(&temperature_c) != kStatus_Success;
                if (i2c_failed)
                {
                    temperature_c = 20.0f;
                }

                char message[96] = {0};
                char line1[17] = {0};
                char line2[17] = {0};
                size_t length = 0U;
                size_t lcd_length = 0U;

                if (i2c_failed)
                {
                    AppendText(message, sizeof(message), &length, "AVISO:I2C;20C ");
                }
                AppendText(message, sizeof(message), &length, "T:");
                AppendTemperature(message, sizeof(message), &length, temperature_c, false);
                AppendText(line1, sizeof(line1), &lcd_length, "T:");
                AppendTemperature(line1, sizeof(line1), &lcd_length, temperature_c, true);

                lcd_length = 0U;
                const bool valid_distance = latest_sonar_result == kHcsr04_Echo;
                AppendText(line2, sizeof(line2), &lcd_length, "D:");

                uint16_t sonar_distance_mm = 0U;
                AppendText(message, sizeof(message), &length, " UMBRAL:");
                AppendUnsigned(message, sizeof(message), &length, alarm_threshold_cm);
                AppendText(message, sizeof(message), &length, "cm D:");
                if (valid_distance)
                {
                    const float distance_cm =
                        ((float)latest_echo_us * (331.3f + 0.606f * temperature_c)) / 20000.0f;
                    if ((distance_cm >= 2.0f) && (distance_cm <= 400.0f))
                    {
                        sonar_distance_mm = (uint16_t)(distance_cm * 10.0f + 0.5f);
                        AppendUnsigned(line2, sizeof(line2), &lcd_length, sonar_distance_mm / 10U);
                        AppendChar(line2, sizeof(line2), &lcd_length, '.');
                        AppendUnsigned(line2, sizeof(line2), &lcd_length, sonar_distance_mm % 10U);
                        AppendText(line2, sizeof(line2), &lcd_length, "cm");
                        AppendUnsigned(message, sizeof(message), &length, sonar_distance_mm / 10U);
                        AppendChar(message, sizeof(message), &length, '.');
                        AppendUnsigned(message, sizeof(message), &length, sonar_distance_mm % 10U);
                        AppendText(message, sizeof(message), &length, " cm ECHO:");
                        AppendUnsigned(message, sizeof(message), &length, latest_echo_us);
                        AppendText(message, sizeof(message), &length, " us");
                    }
                    else
                    {
                        AppendText(line2, sizeof(line2), &lcd_length, "---.-cm");
                        AppendText(message, sizeof(message), &length, "---.-cm fuera de rango ECHO:");
                        AppendUnsigned(message, sizeof(message), &length, latest_echo_us);
                        AppendText(message, sizeof(message), &length, " us");
                    }
                }
                else
                {
                    AppendText(line2, sizeof(line2), &lcd_length, "---.-cm");
                    AppendText(message, sizeof(message), &length, "---.-cm ECHO:--- us sin eco");
                }
                const uint16_t dac_millivolts = DistanceDac_SetSonarDistanceMm(sonar_distance_mm);
                AppendText(message, sizeof(message), &length, " DAC:");
                AppendUnsigned(message, sizeof(message), &length, dac_millivolts);
                AppendText(message, sizeof(message), &length, "mV\r\n");

                (void)non_blocking_printf(message);
                if (lcd_status == kStatus_Success)
                {
                    /* Distance uses at most nine cells; the angle fits in the
                     * remaining seven, including its leading space and degree sign. */
                    AppendText(line2, sizeof(line2), &lcd_length, " A:");
                    AppendUnsigned(line2, sizeof(line2), &lcd_length, Stepper_GetAngleDegrees());
                    AppendChar(line2, sizeof(line2), &lcd_length, (char)0xDF);
                    (void)LCD_QueueLines(line1, line2);
                }
            }

            if (lcd_status == kStatus_Success)
            {
                LCD_Poll();
            }
            const char key = Keypad_Poll(now);
            if (key != '\0')
            {
                ManualAngle_HandleKey(key);
                char response[4] = {key, '\r', '\n', '\0'};
                (void)non_blocking_printf(response);
            }
        }
    }
}
