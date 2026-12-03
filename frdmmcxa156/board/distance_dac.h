#ifndef DISTANCE_DAC_H_
#define DISTANCE_DAC_H_
#include <stdint.h>
void DistanceDac_Init(void);
/* Map 0..3000 mm to 0..3000 mV and return the nominal output in millivolts. */
uint16_t DistanceDac_SetDistanceMm(uint16_t distanceMm);
#endif