#ifndef DISTANCE_DAC_H_
#define DISTANCE_DAC_H_
#include <stdint.h>
void DistanceDac_Init(void);
/* Linear 0..300 cm mapping to 0..3.0 V; requires a 3.0 V DAC reference. */
uint16_t DistanceDac_SetDistanceCm(uint16_t distanceCm);
#endif