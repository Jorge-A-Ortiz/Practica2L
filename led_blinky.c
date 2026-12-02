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
            if (result == kHcsr04_Echo)
            {
                char message[32];
                (void)snprintf(message, sizeof(message), "ECHO: %lu us\r\n", (unsigned long)echo_us);
                (void)non_blocking_printf(message);
            }
            else if (result == kHcsr04_NoEcho)
            {
                (void)non_blocking_printf("ECHO: sin eco\r\n");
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


