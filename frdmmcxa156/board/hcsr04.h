#ifndef HCSR04_H
#define HCSR04_H

#include <stdint.h>
#include "fsl_common.h"

typedef enum
{
    kHcsr04_Pending,
    kHcsr04_Distance,
    kHcsr04_I2cError,
} hcsr04_result_t;

/* Call from the main loop. Outputs are written only for their respective result. */
hcsr04_result_t Hcsr04_Poll(uint32_t now_ms, uint32_t *distance_mm, status_t *i2c_status);

#endif /* HCSR04_H */
