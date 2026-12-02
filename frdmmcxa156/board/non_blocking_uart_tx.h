#ifndef NON_BLOCKING_UART_TX_H
#define NON_BLOCKING_UART_TX_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Enqueues the whole null-terminated string for interrupt-driven transmission.
 * Returns false if the TX ring has insufficient space; no partial string is queued. */
bool non_blocking_printf(const char *text);

/* Internal hook used by the LPUART0 interrupt handler. */
void non_blocking_uart_tx_irq(void);

#ifdef __cplusplus
}
#endif

#endif /* NON_BLOCKING_UART_TX_H */
