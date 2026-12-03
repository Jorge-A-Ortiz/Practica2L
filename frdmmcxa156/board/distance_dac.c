#include "distance_dac.h"
#include "peripherals.h"
#include "fsl_dac.h"

#define DAC_CODE_MAX 4095U
#define DAC_REFERENCE_MV 3300U /* DAC0 uses VDDA on the FRDM-MCXA156. */
#define DAC_MAX_OUTPUT_MV 3000U

void DistanceDac_Init(void)
{
    DAC_SetData(DAC0_PERIPHERAL, 0U);
}

uint16_t DistanceDac_SetDistanceMm(uint16_t distanceMm)
{
    /* 3000 mm maps to 3000 mV, so each millimeter is one millivolt. */
    const uint16_t targetMv = distanceMm > DAC_MAX_OUTPUT_MV ? DAC_MAX_OUTPUT_MV : distanceMm;
    const uint16_t code = (uint16_t)(((uint32_t)targetMv * DAC_CODE_MAX + DAC_REFERENCE_MV / 2U) /
                                     DAC_REFERENCE_MV);
    DAC_SetData(DAC0_PERIPHERAL, code);
    return targetMv;
}