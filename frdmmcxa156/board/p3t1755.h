#ifndef P3T1755_H
#define P3T1755_H

#include <stdbool.h>
#include <stdint.h>
#include "fsl_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define P3T1755_I2C_ADDRESS (0x48U)

void P3T1755_Init(void);
/* Call from the main loop. A true result reports a completed read or its error. */
bool P3T1755_Poll(uint32_t now_ms, float *temperature_c, status_t *status);

#ifdef __cplusplus
}
#endif

#endif /* P3T1755_H */
