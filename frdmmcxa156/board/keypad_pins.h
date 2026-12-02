#ifndef KEYPAD_PINS_H
#define KEYPAD_PINS_H

#include "fsl_gpio.h"

/* Scan rows, in order from J3-1 to J3-7 on the odd-numbered side. */
#define KEYPAD_R1_GPIO GPIO2
#define KEYPAD_R1_PIN  7U
#define KEYPAD_R2_GPIO GPIO2
#define KEYPAD_R2_PIN  20U
#define KEYPAD_R3_GPIO GPIO3
#define KEYPAD_R3_PIN  11U
#define KEYPAD_R4_GPIO GPIO3
#define KEYPAD_R4_PIN  10U

/* Columns with pull-up, in order from J3-9 to J3-15. */
#define KEYPAD_C1_GPIO GPIO3
#define KEYPAD_C1_PIN  9U
#define KEYPAD_C2_GPIO GPIO3
#define KEYPAD_C2_PIN  8U
#define KEYPAD_C3_GPIO GPIO3
#define KEYPAD_C3_PIN  7U
#define KEYPAD_C4_GPIO GPIO3
#define KEYPAD_C4_PIN  6U

#endif /* KEYPAD_PINS_H */
