#include "non_blocking_uart_tx.h"

#include <stddef.h>
#include <stdint.h>
#include "fsl_common.h"
#include "fsl_lpuart.h"

#define UART_TX_RING_SIZE 1024U
#define UART_TX_RING_MASK (UART_TX_RING_SIZE - 1U)

static uint8_t s_txRing[UART_TX_RING_SIZE];
static volatile uint16_t s_txHead;
static volatile uint16_t s_txTail;

bool non_blocking_printf(const char *text)
{
    if (text == NULL)
    {
        return false;
    }

    uint32_t primask = DisableGlobalIRQ();
    uint16_t used = (uint16_t)((s_txHead - s_txTail) & UART_TX_RING_MASK);
    size_t length = 0U;

    while ((text[length] != '\0') && (length < UART_TX_RING_SIZE))
    {
        ++length;
    }

    if ((length >= UART_TX_RING_SIZE) || (length > (UART_TX_RING_SIZE - 1U - used)))
    {
        EnableGlobalIRQ(primask);
        return false;
    }

    for (size_t i = 0U; i < length; ++i)
    {
        s_txRing[s_txHead] = (uint8_t)text[i];
        s_txHead = (uint16_t)((s_txHead + 1U) & UART_TX_RING_MASK);
    }

    if (length > 0U)
    {
        LPUART_EnableInterrupts(LPUART0, kLPUART_TxDataRegEmptyInterruptEnable);
    }

    EnableGlobalIRQ(primask);
    return true;
}

void non_blocking_uart_tx_irq(void)
{
    if (s_txTail != s_txHead)
    {
        LPUART_WriteByte(LPUART0, s_txRing[s_txTail]);
        s_txTail = (uint16_t)((s_txTail + 1U) & UART_TX_RING_MASK);
    }
    else
    {
        LPUART_DisableInterrupts(LPUART0, kLPUART_TxDataRegEmptyInterruptEnable);
    }
}
