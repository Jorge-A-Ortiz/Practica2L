#include "distance_dac.h"
#include "peripherals.h"
#include "fsl_dac.h"
#include "fsl_common.h"

#define DAC_CODE_MAX 4095U
#define DAC_REFERENCE_MV 3300U
#define DAC_MAX_OUTPUT_MV 3000U
#define SINE_SAMPLES 32U
#define TONE_SAMPLE_RATE_HZ 8000U
#define TONE_LOW_HZ 600U
#define TONE_HIGH_HZ 1200U
#define SWEEP_INTERVAL_SAMPLES 8U /* Update pitch every 1 ms. */
#define SWEEP_INCREMENT 322123U
#define TONE_AMPLITUDE_CODE 614U /* About 30% of full-scale amplitude. */
#define PHASE_INCREMENT(hz) ((uint32_t)(((uint64_t)(hz) << 32U) / TONE_SAMPLE_RATE_HZ))

static const int16_t s_sine[SINE_SAMPLES] = {
    0, 399, 783, 1137, 1447, 1697, 1884, 1995, 2031, 1995, 1884, 1697, 1447, 1137, 783, 399,
    0, -399, -783, -1137, -1447, -1697, -1884, -1995, -2031, -1995, -1884, -1697, -1447, -1137, -783, -399
};

static volatile bool s_toneMode;
static uint16_t s_distanceCode;
static uint32_t s_phaseAccumulator;
static uint32_t s_phaseIncrement;
static uint16_t s_sweepSampleCounter;
static bool s_sweepUp;

void DistanceDac_Init(void)
{
    s_toneMode = false;
    s_distanceCode = 0U;
    s_phaseAccumulator = 0U;
    s_phaseIncrement = PHASE_INCREMENT(TONE_LOW_HZ);
    s_sweepSampleCounter = 0U;
    s_sweepUp = true;
    DAC_SetData(DAC0_PERIPHERAL, 0U);
}

uint16_t DistanceDac_SetSonarDistanceMm(uint16_t sonarDistanceMm)
{
    const uint16_t millivolts = (sonarDistanceMm > DAC_MAX_OUTPUT_MV) ? DAC_MAX_OUTPUT_MV : sonarDistanceMm;
    s_distanceCode = (uint16_t)(((uint32_t)millivolts * DAC_CODE_MAX + DAC_REFERENCE_MV / 2U) / DAC_REFERENCE_MV);
    if (!s_toneMode)
    {
        DAC_SetData(DAC0_PERIPHERAL, s_distanceCode);
    }
    return millivolts;
}

void DistanceDac_SetToneMode(bool enabled)
{
    if (s_toneMode == enabled)
    {
        return;
    }
    const uint32_t primask = DisableGlobalIRQ();
    s_toneMode = enabled;
    s_phaseAccumulator = 0U;
    s_phaseIncrement = PHASE_INCREMENT(TONE_LOW_HZ);
    s_sweepSampleCounter = 0U;
    s_sweepUp = true;
    if (!s_toneMode)
    {
        DAC_SetData(DAC0_PERIPHERAL, s_distanceCode);
    }
    EnableGlobalIRQ(primask);
}

bool DistanceDac_IsToneMode(void)
{
    return s_toneMode;
}

void DistanceDac_Tick(void)
{
    if (!s_toneMode)
    {
        return;
    }

    const uint8_t index = (uint8_t)(s_phaseAccumulator >> 27U);
    const int32_t centered = ((int32_t)s_sine[index] * TONE_AMPLITUDE_CODE) / 2031;
    const uint16_t output = (uint16_t)(2048 + centered);
    DAC_SetData(DAC0_PERIPHERAL, output);
    s_phaseAccumulator += s_phaseIncrement;

    if (++s_sweepSampleCounter >= SWEEP_INTERVAL_SAMPLES)
    {
        s_sweepSampleCounter = 0U;
        const uint32_t low = PHASE_INCREMENT(TONE_LOW_HZ);
        const uint32_t high = PHASE_INCREMENT(TONE_HIGH_HZ);
        if (s_sweepUp)
        {
            if (s_phaseIncrement + SWEEP_INCREMENT >= high)
            {
                s_phaseIncrement = high;
                s_sweepUp = false;
            }
            else
            {
                s_phaseIncrement += SWEEP_INCREMENT;
            }
        }
        else if (s_phaseIncrement <= low + SWEEP_INCREMENT)
        {
            s_phaseIncrement = low;
            s_sweepUp = true;
        }
        else
        {
            s_phaseIncrement -= SWEEP_INCREMENT;
        }
    }
}