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
#include <stdio.h>
#include "keypad.h"
#include "lcd.h"
#include "non_blocking_uart_rx.h"
#include "non_blocking_uart_tx.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/*******************************************************************************
 * Variables
 ******************************************************************************/
static volatile uint32_t s_tick_ms;

/*******************************************************************************
 * Code
 ******************************************************************************/
void SysTick_Handler(void)
{
    /* Toggle pin connected to LED */
    GPIO_PortToggle(BOARD_LED_GPIO, 1u << BOARD_LED_GPIO_PIN);
}

void CTIMER0_TimebaseCB(uint32_t flags)
{
    if ((flags & kCTIMER_Match0Flag) != 0U)
    {
        ++s_tick_ms;
    }
}

/*!
 * @brief Main function
 */
int main(void)
{
    BOARD_InitHardware();
    if (!non_blocking_uart_init())
    {
        while (1) { }
    }
    Keypad_Init();
    Hcsr04_Init();
    CTIMER_StartTimer(CTIMER0_PERIPHERAL);

    (void)non_blocking_printf("SonarStep\r\nModo: MANUAL\r\n");
    const status_t lcd_status = LCD_Init();
    if (lcd_status != kStatus_Success)
    {
        (void)non_blocking_printf("LCD: error de inicializacion\r\n");
    }

    char received_line[NON_BLOCKING_UART_LINE_MAX];
    uint32_t last_scan = s_tick_ms;
    uint32_t last_trigger = last_scan;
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
            uint32_t echo_us;
            const hcsr04_result_t result = Hcsr04_TakeResult(&echo_us);
            if (result == kHcsr04_Echo || result == kHcsr04_NoEcho)
            {
                float temperature_c;
                if (P3T1755_ReadCelsius(&temperature_c) != kStatus_Success)
                {
                    temperature_c = 20.0f;
                    (void)non_blocking_printf("Aviso: fallo I2C P3T1755; usando 20 C\r\n");
                }

                char message[64];
                char line1[17];
                char line2[17];
                const uint32_t temp_hundredths = (uint32_t)((temperature_c < 0.0f ? -temperature_c : temperature_c) * 100.0f + 0.5f);
                const char sign = temperature_c < 0.0f ? '-' : '+';
                const float distance_cm = (result == kHcsr04_Echo)
                    ? ((float)echo_us * (331.3f + 0.606f * temperature_c)) / 20000.0f
                    : 0.0f;
                if (result == kHcsr04_Echo && distance_cm >= 2.0f && distance_cm <= 400.0f)
                {
                    const uint32_t distance_tenths = (uint32_t)(distance_cm * 10.0f + 0.5f);
                    (void)snprintf(message, sizeof(message), "T:%c%lu.%02lu C D:%lu.%lu cm ECHO:%lu us\r\n",
                                   sign, (unsigned long)(temp_hundredths / 100U),
                                   (unsigned long)(temp_hundredths % 100U),
                                   (unsigned long)(distance_tenths / 10U),
                                   (unsigned long)(distance_tenths % 10U), (unsigned long)echo_us);
                    (void)snprintf(line2, sizeof(line2), "D:%lu.%lu cm",
                                   (unsigned long)(distance_tenths / 10U),
                                   (unsigned long)(distance_tenths % 10U));
                }
                else if (result == kHcsr04_Echo)
                {
                    (void)snprintf(message, sizeof(message), "T:%c%lu.%02lu C D:---.-cm ECHO:%lu us fuera de rango\r\n",
                                   sign, (unsigned long)(temp_hundredths / 100U),
                                   (unsigned long)(temp_hundredths % 100U), (unsigned long)echo_us);
                    (void)snprintf(line2, sizeof(line2), "D:---.-cm");
                }
                else
                {
                    (void)snprintf(message, sizeof(message), "T:%c%lu.%02lu C D:---.-cm sin eco\r\n",
                                   sign, (unsigned long)(temp_hundredths / 100U),
                                   (unsigned long)(temp_hundredths % 100U));
                    (void)snprintf(line2, sizeof(line2), "D:---.-cm");
                }
                (void)snprintf(line1, sizeof(line1), "T:%c%lu.%02lu C", sign,
                               (unsigned long)(temp_hundredths / 100U),
                               (unsigned long)(temp_hundredths % 100U));
                (void)non_blocking_printf(message);
                if (lcd_status == kStatus_Success)
                {
                    (void)LCD_QueueLines(line1, line2);
                }
            }
            if (now - last_trigger >= 100U && Hcsr04_Start())
            {
                last_trigger = now;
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



