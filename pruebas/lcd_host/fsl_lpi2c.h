#ifndef LCD_HOST_FSL_LPI2C_H
#define LCD_HOST_FSL_LPI2C_H
#include "fsl_common.h"
typedef struct { int unused; } LPI2C_Type;
typedef struct { int unused; } lpi2c_master_handle_t;
typedef struct {
    uint16_t slaveAddress;
    int direction;
    uint8_t *data;
    size_t dataSize;
    unsigned flags;
} lpi2c_master_transfer_t;
enum { kLPI2C_Write = 0, kLPI2C_TransferDefaultFlag = 0 };
typedef void (*lcd_test_callback_t)(LPI2C_Type *, lpi2c_master_handle_t *, status_t, void *);
void LPI2C_MasterTransferCreateHandle(LPI2C_Type *, lpi2c_master_handle_t *, lcd_test_callback_t, void *);
status_t LPI2C_MasterTransferNonBlocking(LPI2C_Type *, lpi2c_master_handle_t *, lpi2c_master_transfer_t *);
#endif
