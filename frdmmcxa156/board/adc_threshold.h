#ifndef ADC_THRESHOLD_H_
#define ADC_THRESHOLD_H_

#include <stdbool.h>
#include <stdint.h>

#define ADC_THRESHOLD_MIN_CM 5U
#define ADC_THRESHOLD_MAX_CM 200U

/* ADC1 is initialized by ConfigTools; sampling and averaging run from ADC IRQs. */
void ADCThreshold_Init(void);
bool ADCThreshold_Start(void);
bool ADCThreshold_Take(uint16_t *thresholdCm);
uint16_t ADCThreshold_GetLatest(void);

#endif