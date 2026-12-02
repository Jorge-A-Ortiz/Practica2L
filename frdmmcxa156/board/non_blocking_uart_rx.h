#ifndef NON_BLOCKING_UART_RX_H
#define NON_BLOCKING_UART_RX_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NON_BLOCKING_UART_LINE_MAX 128U

/* Initializes LPUART0 at 115200 8N1 and enables RX interrupts.
 * Call once after BOARD_InitHardware(). */
bool non_blocking_uart_init(void);

/* Polls received bytes without waiting. Returns true when one complete CR/LF
 * terminated line is copied to text. text needs NON_BLOCKING_UART_LINE_MAX bytes. */
bool non_blocking_gets(char *text);

/* Number of bytes discarded because the RX ring or line buffer filled up. */
uint32_t non_blocking_uart_rx_overflows(void);

#ifdef __cplusplus
}
#endif

#endif /* NON_BLOCKING_UART_RX_H */
