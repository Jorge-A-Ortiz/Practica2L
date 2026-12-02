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
#include "p3t1755.h"
#include "keypad.h"
#include "lcd.h"
#include "non_blocking_uart_rx.h"
#include "non_blocking_uart_tx.h"

#include <stddef.h>
#include <stdint.h>

#define TELEMETRY_PERIOD_MS 100U
#define DISTANCE_MIN_MM 20U
#define DISTANCE_MAX_MM 4000U

static volatile uint32_t s_tick_ms;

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

static void AppendTemperature(char *buffer, size_t capacity, size_t *length, float temperature_c)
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
    /* Extended ASCII 248 is the degree sign in CP437 terminals. */
    AppendChar(buffer, capacity, length, (char)248);
    AppendChar(buffer, capacity, length, 'C');
}

void SysTick_Handler(void)
{
    GPIO_PortToggle(BOARD_LED_GPIO, 1u << BOARD_LED_GPIO_PIN);
}

void CTIMER0_TimebaseCB(uint32_t flags)
{
    if ((flags & kCTIMER_Match0Flag) != 0U)
    {
        ++s_tick_ms;
    }
}

int main(void)
{
    BOARD_InitHardware();
    if (!non_blocking_uart_init())
    {
        while (1) { }
    }

    Keypad_Init();
    CTIMER_StartTimer(CTIMER0_PERIPHERAL);

    (void)non_blocking_printf("SonarStep\r\nModo: MANUAL\r\n");
    const status_t lcd_status = LCD_Init();
    if (lcd_status != kStatus_Success)
    {
        (void)non_blocking_printf("LCD: error de inicializacion\r\n");
    }

    char received_line[NON_BLOCKING_UART_LINE_MAX];
    uint32_t last_scan = s_tick_ms;
    uint32_t last_telemetry = last_scan;
    uint32_t latest_distance_mm = 0U;
    status_t sonar_i2c_status = kStatus_Success;
    hcsr04_result_t latest_sonar_result = kHcsr04_Pending;

    while (1)
    {
        if (non_blocking_gets(received_line))
        {
            (void)non_blocking_printf(received_line);
            (void)non_blocking_printf("\r\n");
        }

        const uint32_t now = s_tick_ms;
        if (now != last_scan)
        {
            last_scan = now;
            if (!LCD_IsTransferInFlight())
            {
                const hcsr04_result_t result = Hcsr04_Poll(now, &latest_distance_mm, &sonar_i2c_status);
                if (result != kHcsr04_Pending)
                {
                    latest_sonar_result = result;
                }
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
                AppendTemperature(message, sizeof(message), &length, temperature_c);
                AppendText(line1, sizeof(line1), &lcd_length, "T:");
                AppendTemperature(line1, sizeof(line1), &lcd_length, temperature_c);

                lcd_length = 0U;
                const bool valid_distance = latest_sonar_result == kHcsr04_Distance &&
                    latest_distance_mm >= DISTANCE_MIN_MM && latest_distance_mm <= DISTANCE_MAX_MM;
                AppendText(line2, sizeof(line2), &lcd_length, "D:");
                if (valid_distance)
                {
                    AppendUnsigned(line2, sizeof(line2), &lcd_length, latest_distance_mm / 10U);
                    AppendChar(line2, sizeof(line2), &lcd_length, '.');
                    AppendUnsigned(line2, sizeof(line2), &lcd_length, latest_distance_mm % 10U);
                    AppendText(line2, sizeof(line2), &lcd_length, "cm");
                }
                else
                {
                    AppendText(line2, sizeof(line2), &lcd_length, "---.-cm");
                }

                AppendChar(message, sizeof(message), &length, ' ');
                AppendText(message, sizeof(message), &length, line2);
                if (latest_sonar_result == kHcsr04_I2cError)
                {
                    AppendText(message, sizeof(message), &length,
                               sonar_i2c_status == kStatus_LPI2C_Nak ? " I2C 0x57 sin ACK" : " I2C 0x57 error ");
                    if (sonar_i2c_status != kStatus_LPI2C_Nak)
                    {
                        AppendUnsigned(message, sizeof(message), &length, (uint32_t)sonar_i2c_status);
                    }
                }
                else if (latest_sonar_result == kHcsr04_Distance && !valid_distance)
                {
                    AppendText(message, sizeof(message), &length, " fuera de rango: ");
                    AppendUnsigned(message, sizeof(message), &length, latest_distance_mm);
                    AppendText(message, sizeof(message), &length, " mm");
                }
                AppendText(message, sizeof(message), &length, "\r\n");

                (void)non_blocking_printf(message);
                if (lcd_status == kStatus_Success)
                {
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
                char response[4] = {key, '\r', '\n', '\0'};
                (void)non_blocking_printf(response);
            }
        }
    }
}

