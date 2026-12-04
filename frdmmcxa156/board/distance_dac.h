#ifndef DISTANCE_DAC_H_
#define DISTANCE_DAC_H_
#include <stdbool.h>
#include <stdint.h>
void DistanceDac_Init(void);
uint16_t DistanceDac_SetSonarDistanceMm(uint16_t sonarDistanceMm);
void DistanceDac_SetToneMode(bool enabled);
bool DistanceDac_IsToneMode(void);
/* Call at 8 kHz from CTIMER ISR to synthesize a swept sine tone. */
void DistanceDac_Tick(void);
#endif