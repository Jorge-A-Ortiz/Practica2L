#ifndef LCD_HOST_PERIPHERALS_H
#define LCD_HOST_PERIPHERALS_H
#include "fsl_lpi2c.h"
extern LPI2C_Type test_bus;
#define LPI2C3_PERIPHERAL (&test_bus)
status_t BOARD_SensorI2cTransfer(LPI2C_Type *, lpi2c_master_transfer_t *);
#endif
