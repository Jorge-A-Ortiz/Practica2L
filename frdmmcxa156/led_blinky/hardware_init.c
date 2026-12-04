/*
 * Copyright 2024 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
/*${header:start}*/
#include "pin_mux.h"
#include "peripherals.h"
#include "fsl_clock.h"
#include "fsl_reset.h"
#include "board.h"
#include "app.h"
#include <stdbool.h>
/*${header:end}*/

/*${function:start}*/
void BOARD_InitHardware(void)
{
    BOARD_InitPins();
    BOARD_InitDebugConsole();
    BOARD_BootClockFRO12M();
    /* Start the DAC functional clock before initializing DAC0. */
    CLOCK_AttachClk(kFRO12M_to_DAC0);
    CLOCK_SetClockDiv(kCLOCK_DivDAC0, 1U);
    BOARD_InitBootPeripherals();

    LED_RED_INIT(LOGIC_LED_OFF);
}
/*${function:end}*/
