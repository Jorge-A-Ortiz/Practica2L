#ifndef HCSR04_H
#define HCSR04_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    kHcsr04_Pending,
    kHcsr04_Echo,
    kHcsr04_NoEcho,
} hcsr04_result_t;

/* TRIG is P3_17; ECHO is captured on CTIMER1 CAP0 via P1_6 / CT_INP6. */
void Hcsr04_Init(void);
bool Hcsr04_Start(void);
hcsr04_result_t Hcsr04_TakeResult(uint32_t *echo_us);

#endif /* HCSR04_H */
