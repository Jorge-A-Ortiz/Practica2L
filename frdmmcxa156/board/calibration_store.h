#ifndef CALIBRATION_STORE_H_
#define CALIBRATION_STORE_H_

#include <stdbool.h>
#include <stdint.h>
#include "fsl_common.h"

status_t CalibrationStore_Init(void);
bool CalibrationStore_LoadSteps(uint32_t *stepsPerRevolution);
status_t CalibrationStore_SaveSteps(uint32_t stepsPerRevolution);

#endif