#ifndef SONARSTEP_STEPPER_H
#define SONARSTEP_STEPPER_H

#include <stdbool.h>
#include <stdint.h>

#define STEPPER_MAX_ANGLE_DEGREES 180U

void Stepper_Init(void);

/* Configure SW2 (P1_7), after Hcsr04_Init and before starting CTIMER0. */
void Stepper_InitEmergencyStop(void);

/* Latched on SW2 press. Remains true until reboot in Hito 3.
 * Hito 5 can use this state to enter FALLA and implement explicit recovery. */
bool Stepper_IsEmergencyStopped(void);

/* Set an absolute target from 0 to 180 degrees relative to startup.
 * Returns false for an invalid target or an active emergency stop. */
bool Stepper_Goto(uint32_t degrees);

/* Read the estimated current angle (rounded degrees), based on executed steps. */
uint32_t Stepper_GetAngleDegrees(void);

/* Call from the 1 ms timer interrupt. */
void Stepper_Tick(void);

#endif /* SONARSTEP_STEPPER_H */
