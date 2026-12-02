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

void Hcsr04_Init(void);
bool Hcsr04_Start(void);
/* A valid echo writes the measured pulse width to echo_us. */
hcsr04_result_t Hcsr04_TakeResult(uint32_t *echo_us);

#endif /* HCSR04_H */
