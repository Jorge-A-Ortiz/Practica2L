#include "distance_dac.h"
#include "peripherals.h"
#include "fsl_dac.h"

#define DAC_CODE_MAX 4095U
#define DISTANCE_MAX_CM 300U

void DistanceDac_Init(void)
{
    DAC_SetData(DAC0_PERIPHERAL, 0U);
}

uint16_t DistanceDac_SetDistanceCm(uint16_t distanceCm)
{
    if (distanceCm > DISTANCE_MAX_CM) distanceCm = DISTANCE_MAX_CM;
    const uint16_t code = (uint16_t)(((uint32_t)distanceCm * DAC_CODE_MAX + 150U) / DISTANCE_MAX_CM);
    DAC_SetData(DAC0_PERIPHERAL, code);
    return code;
}