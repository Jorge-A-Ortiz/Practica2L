#ifndef SONARSTEP_STEPPER_H
#define SONARSTEP_STEPPER_H

#include <stdbool.h>
#include <stdint.h>

#define STEPPER_MAX_ANGLE_DEGREES 180U
#define STEPPER_MIN_STEPS_PER_REVOLUTION 512U
#define STEPPER_MAX_STEPS_PER_REVOLUTION 16384U

void Stepper_Init(void);

/* Configure SW2 (P1_7), after Hcsr04_Init and before starting CTIMER0. */
void Stepper_InitEmergencyStop(void);

/* Cancel motion and cut the coils. Preserves the current fault interlock. */
void Stepper_Stop(void);

/* Cut the coils and cancel motion until the fault is explicitly cleared. */
void Stepper_StopForFault(void);
bool Stepper_IsFaultStopped(void);

/* Clear the interlock only after SW2 is released. The old target stays canceled. */
bool Stepper_ClearFault(void);

uint32_t Stepper_GetStepsPerRevolution(void);
bool Stepper_SetStepsPerRevolution(uint32_t stepsPerRevolution);

/* Set an absolute target from 0 to 180 degrees relative to startup.
 * Returns false for an invalid target or an active fault. */
bool Stepper_Goto(uint32_t degrees);

/* Use the faster cruise speed for the measured sweep. */
bool Stepper_GotoScanPoint(uint32_t degrees);

/* True when the target is reached and the final phase has been released. */
bool Stepper_HasReachedTarget(void);

/* Read the estimated current angle (rounded degrees), based on executed steps. */
uint32_t Stepper_GetAngleDegrees(void);

/* Call from the 1 ms timer interrupt. */
void Stepper_Tick(void);

#endif /* SONARSTEP_STEPPER_H */
