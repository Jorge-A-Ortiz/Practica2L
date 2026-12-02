/*
 * Copyright 2019 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "board.h"
#include "app.h"
#include "fsl_ctimer.h"
#include "fsl_debug_console.h"
#include "fsl_port.h"
#include "fsl_reset.h"
#include "keypad.h"
#include "lcd.h"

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

void CTIMER0_IRQHandler(void)
{
    CTIMER_ClearStatusFlags(CTIMER0, kCTIMER_Match0Flag);
    ++s_tick_ms;
    SDK_ISR_EXIT_BARRIER;
}

static void InitMillisecondTick(void)
{
    ctimer_config_t config;
    const ctimer_match_config_t match = {
        .matchValue = BOARD_BOOTCLOCKFRO12M_CORE_CLOCK / 1000U,
        .enableCounterReset = true,
        .enableInterrupt = true,
    };

    CLOCK_AttachClk(kFRO12M_to_CTIMER0);
    CLOCK_SetClockDiv(kCLOCK_DivCTIMER0, 1U);
    CTIMER_GetDefaultConfig(&config);
    CTIMER_Init(CTIMER0, &config);
    CTIMER_SetupMatch(CTIMER0, kCTIMER_Match_0, &match);
    CTIMER_StartTimer(CTIMER0);
}

static void InitKeypadConsole(void)
{
    /* Only TX is needed for this diagnostic. */
    const port_pin_config_t tx = {.mux = kPORT_MuxAlt2, .inputBuffer = kPORT_InputBufferEnable};
    CLOCK_EnableClock(kCLOCK_GatePORT0);
    RESET_ReleasePeripheralReset(kPORT0_RST_SHIFT_RSTn);
    PORT_SetPinConfig(PORT0, 3U, &tx);
    BOARD_InitDebugConsole();
}

/*!
 * @brief Main function
 */
int main(void)
{
    BOARD_InitHardware();
    InitKeypadConsole();
    Keypad_Init();
    InitMillisecondTick();

    PRINTF("SonarStep\r\nModo: MANUAL\r\n");
    const status_t lcd_status = LCD_Init();
    if (lcd_status != kStatus_Success)
    {
        PRINTF("LCD: error de inicializacion (%d)\r\n", (int)lcd_status);
    }

    uint32_t last_scan = s_tick_ms;
    while (1)
    {
        const uint32_t now = s_tick_ms;
        if (now != last_scan)
        {
            last_scan = now;
            if (lcd_status == kStatus_Success)
            {
                LCD_Poll();
            }
            const char key = Keypad_Poll(now);
            if (key != '\0')
            {
                PRINTF("%c\r\n", key);
            }
        }
    }
}
