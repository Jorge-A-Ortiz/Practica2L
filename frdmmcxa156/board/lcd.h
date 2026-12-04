#ifndef SONARSTEP_LCD_H
#define SONARSTEP_LCD_H

#include "fsl_common.h"

/* Blocking initialization only: displays the SonarStep welcome screen. */
status_t LCD_Init(void);

/* Submit the latest two lines (16 characters, padded with spaces).
 * Accepts replacements while busy; unchanged characters are not written.
 * Call from the main loop, not an ISR. Returns an error if LCD is faulted. */
status_t LCD_QueueLines(const char *line1, const char *line2);

/* Service one asynchronous transfer. Call once per millisecond. */
void LCD_Poll(void);

/* True while this LCD driver owns a hardware transfer on LPI2C3. */
bool LCD_IsTransferInFlight(void);

/* Busy until the latest submitted text is displayed; success when equal.
 * A non-busy I2C error requires reinitialization. */
status_t LCD_GetUpdateStatus(void);

#endif /* SONARSTEP_LCD_H */
