#ifndef SONARSTEP_STEPPER_H
#define SONARSTEP_STEPPER_H

#include <stdbool.h>
#include <stdint.h>

#define STEPPER_MAX_ANGLE_DEGREES 180U

void Stepper_Init(void);

/* Set an absolute target from 0 to 180 degrees relative to the startup position. */
bool Stepper_Goto(uint32_t degrees);

/* Read the estimated current angle (rounded degrees), based on executed steps. */
uint32_t Stepper_GetAngleDegrees(void);

/* Call from the 1 ms timer interrupt. */
void Stepper_Tick(void);

#endif /* SONARSTEP_STEPPER_H */
