#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>

void Keypad_Init(void);

/* Poll once per millisecond. Returns a new key or '\0'. */
char Keypad_Poll(uint32_t now_ms);

#endif /* KEYPAD_H */
