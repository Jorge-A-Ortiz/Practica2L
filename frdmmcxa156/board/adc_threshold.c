#include "adc_threshold.h"
#include "peripherals.h"
#include "fsl_lpadc.h"
#include <stddef.h>

#define ADC_TRIGGER_MASK (1UL << ADC1_ADC1_1)
#define ADC_MAX_VALUE 4095UL
#define ADC_RESULT_SHIFT 3U
#define ADC_SAMPLES_PER_RESULT 8U

static volatile bool s_busy;
static volatile bool s_ready;
static volatile uint8_t s_sampleCount;
static volatile uint32_t s_accumulator;
static volatile uint16_t s_thresholdCm = ADC_THRESHOLD_MIN_CM;

void ADCThreshold_Init(void)
{
    s_busy = false;
    s_ready = false;
    s_sampleCount = 0U;
    s_accumulator = 0U;
}

bool ADCThreshold_Start(void)
{
    if (s_busy)
    {
        return false;
    }

    s_sampleCount = 0U;
    s_accumulator = 0U;
    s_busy = true;
    LPADC_DoSoftwareTrigger(ADC1_PERIPHERAL, ADC_TRIGGER_MASK);
    return true;
}

bool ADCThreshold_Take(uint16_t *thresholdCm)
{
    if ((thresholdCm == NULL) || !s_ready)
    {
        return false;
    }

    *thresholdCm = s_thresholdCm;
    s_ready = false;
    return true;
}

uint16_t ADCThreshold_GetLatest(void)
{
    return s_thresholdCm;
}

void ADC1_IRQHandler(void)
{
    const uint32_t flags = LPADC_GetStatusFlags(ADC1_PERIPHERAL);
    if ((flags & kLPADC_TriggerCompletionFlag) != 0U)
    {
        LPADC_ClearStatusFlags(ADC1_PERIPHERAL, kLPADC_TriggerCompletionFlag);

        lpadc_conv_result_t result;
        if (s_busy && LPADC_GetConvResult(ADC1_PERIPHERAL, &result))
        {
            /* Standard single-ended results store the 12-bit value in bits 14:3. */
            s_accumulator += result.convValue >> ADC_RESULT_SHIFT;
            ++s_sampleCount;
            if (s_sampleCount < ADC_SAMPLES_PER_RESULT)
            {
                LPADC_DoSoftwareTrigger(ADC1_PERIPHERAL, ADC_TRIGGER_MASK);
            }
            else
            {
                const uint32_t average = (s_accumulator + (ADC_SAMPLES_PER_RESULT / 2U)) /
                                         ADC_SAMPLES_PER_RESULT;
                s_thresholdCm = ADC_THRESHOLD_MIN_CM +
                    (uint16_t)((average * (ADC_THRESHOLD_MAX_CM - ADC_THRESHOLD_MIN_CM) +
                                (ADC_MAX_VALUE / 2U)) / ADC_MAX_VALUE);
                s_busy = false;
                s_ready = true;
            }
        }
    }
}