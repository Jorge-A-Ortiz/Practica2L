#ifndef SONARSTEP_LCD_H
#define SONARSTEP_LCD_H

#include "fsl_common.h"

/* Blocking initialization only: displays SonarStep / Modo: MANUAL. */
status_t LCD_Init(void);

/* Queue a padded, 16-character update of each line. Returns busy if an
 * earlier update is in progress. Call from the main loop, not an ISR. */
status_t LCD_QueueLines(const char *line1, const char *line2);

/* Service one asynchronous transfer. Call once per millisecond. */
void LCD_Poll(void);

/* True while this LCD driver owns a hardware transfer on LPI2C3. */
bool LCD_IsTransferInFlight(void);

/* Last result of the asynchronous update (busy until completed). */
status_t LCD_GetUpdateStatus(void);

#endif /* SONARSTEP_LCD_H */
