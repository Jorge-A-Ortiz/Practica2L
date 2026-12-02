#ifndef P3T1755_H
#define P3T1755_H

#include "fsl_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define P3T1755_I2C_ADDRESS (0x48U)

/* Reads the temperature register over the already initialized LPI2C0 master. */
status_t P3T1755_ReadCelsius(float *temperature_c);

#ifdef __cplusplus
}
#endif

#endif /* P3T1755_H */
