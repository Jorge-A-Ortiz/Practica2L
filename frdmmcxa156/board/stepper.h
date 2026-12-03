#ifndef SONARSTEP_STEPPER_H
#define SONARSTEP_STEPPER_H

#include <stdbool.h>

void Stepper_Init(void);

/* Start the diagnostic from the main loop. Returns false while it is running. */
bool Stepper_StartTest(void);

/* Call from the 1 ms timer interrupt. */
void Stepper_Tick(void);

#endif /* SONARSTEP_STEPPER_H */
