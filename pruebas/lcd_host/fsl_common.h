#ifndef LCD_HOST_FSL_COMMON_H
#define LCD_HOST_FSL_COMMON_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef int status_t;
enum { kStatus_Success = 0, kStatus_Fail = 1, kStatus_LPI2C_Busy = 2, kStatus_LPI2C_Nak = 3 };
extern uint32_t SystemCoreClock;
void SDK_DelayAtLeastUs(uint32_t us, uint32_t clock);
#endif
