#include "board.h"
#include "non_blocking_uart_rx.h"

#include <stddef.h>
#include <string.h>
#include "fsl_clock.h"
#include "fsl_common.h"
#include "fsl_lpuart.h"
#include "non_blocking_uart_tx.h"

#define UART_RX_RING_SIZE 256U
#define UART_RX_RING_MASK (UART_RX_RING_SIZE - 1U)

static uint8_t s_rxRing[UART_RX_RING_SIZE];
static volatile uint16_t s_rxHead;
static volatile uint16_t s_rxTail;
static volatile uint32_t s_rxOverflows;

static char s_line[NON_BLOCKING_UART_LINE_MAX];
static size_t s_lineLength;
static bool s_discardUntilEol;
static bool s_skipLf;

bool non_blocking_uart_init(void)
{
    lpuart_config_t config;

    CLOCK_AttachClk(BOARD_DEBUG_UART_CLK_ATTACH);
    CLOCK_SetClockDiv(kCLOCK_DivLPUART0, 1U);

    LPUART_GetDefaultConfig(&config);
    config.baudRate_Bps = 115200U;
    config.enableTx = true;
    config.enableRx = true;

    if (LPUART_Init(LPUART0, &config, CLOCK_GetLpuartClkFreq(0U)) != kStatus_Success)
    {
        return false;
    }

    s_rxHead = 0U;
    s_rxTail = 0U;
    s_rxOverflows = 0U;
    s_lineLength = 0U;
    s_discardUntilEol = false;
    s_skipLf = false;

    LPUART_EnableInterrupts(LPUART0,
                            kLPUART_RxDataRegFullInterruptEnable |
                            kLPUART_RxOverrunInterruptEnable);
    EnableIRQ(LPUART0_IRQn);
    return true;
}

void LPUART0_IRQHandler(void)
{
    uint32_t flags = LPUART_GetStatusFlags(LPUART0);

    if ((flags & kLPUART_RxDataRegFullFlag) != 0U)
    {
        uint8_t byte = LPUART_ReadByte(LPUART0);
        uint16_t next = (uint16_t)((s_rxHead + 1U) & UART_RX_RING_MASK);

        if (next != s_rxTail)
        {
            s_rxRing[s_rxHead] = byte;
            s_rxHead = next;
        }
        else
        {
            ++s_rxOverflows;
        }
    }

    if ((flags & kLPUART_RxOverrunFlag) != 0U)
    {
        LPUART_ClearStatusFlags(LPUART0, kLPUART_RxOverrunFlag);
        ++s_rxOverflows;
    }

    if ((flags & kLPUART_TxDataRegEmptyFlag) != 0U)
    {
        non_blocking_uart_tx_irq();
    }

    SDK_ISR_EXIT_BARRIER;
}

bool non_blocking_gets(char *text)
{
    if (text == NULL)
    {
        return false;
    }

    while (s_rxTail != s_rxHead)
    {
        uint8_t byte = s_rxRing[s_rxTail];
        s_rxTail = (uint16_t)((s_rxTail + 1U) & UART_RX_RING_MASK);

        if (s_skipLf)
        {
            s_skipLf = false;
            if (byte == '\n')
            {
                continue;
            }
        }

        if ((byte == '\r') || (byte == '\n'))
        {
            if (byte == '\r')
            {
                s_skipLf = true;
            }

            if (!s_discardUntilEol)
            {
                s_line[s_lineLength] = '\0';
                memcpy(text, s_line, s_lineLength + 1U);
                s_lineLength = 0U;
                return true;
            }

            s_discardUntilEol = false;
            s_lineLength = 0U;
            continue;
        }

        if (s_discardUntilEol)
        {
            continue;
        }

        if (s_lineLength < (NON_BLOCKING_UART_LINE_MAX - 1U))
        {
            s_line[s_lineLength++] = (char)byte;
        }
        else
        {
            s_lineLength = 0U;
            s_discardUntilEol = true;
            ++s_rxOverflows;
        }
    }

    return false;
}

uint32_t non_blocking_uart_rx_overflows(void)
{
    return s_rxOverflows;
}


