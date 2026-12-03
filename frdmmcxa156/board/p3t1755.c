#include "p3t1755.h"

#include <stdint.h>
#include <stddef.h>
#include "fsl_lpi2c.h"
#include "peripherals.h"

status_t P3T1755_ReadCelsius(float *temperature_c)
{
    if (temperature_c == NULL)
    {
        return kStatus_InvalidArgument;
    }

    uint8_t data[2] = {0U, 0U};
    lpi2c_master_transfer_t transfer = {0};
    transfer.slaveAddress = P3T1755_I2C_ADDRESS;
    transfer.direction = kLPI2C_Read;
    transfer.data = data;
    transfer.dataSize = sizeof(data);
    transfer.flags = kLPI2C_TransferDefaultFlag;

    status_t status = LPI2C_MasterTransferBlocking(LPI2C0_PERIPHERAL, &transfer);
    if (status != kStatus_Success)
    {
        return status;
    }

    /* The power-on pointer selects Temp; valid data is signed 12-bit two's complement. */
    int16_t raw = (int16_t)(((uint16_t)data[0] << 8U) | data[1]);
    raw >>= 4U;
    if ((raw & 0x0800) != 0)
    {
        raw = (int16_t)(raw | (int16_t)0xF000);
    }
    *temperature_c = (float)raw * 0.0625f;
    return kStatus_Success;
}
