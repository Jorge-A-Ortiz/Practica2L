#include "hcsr04.h"
#include "peripherals.h"

enum
{
    HCSR04_I2C_ADDRESS = 0x57U,
    HCSR04_MEASURE_COMMAND = 0x01U,
    HCSR04_CONVERSION_MS = 210U,
    HCSR04_PERIOD_MS = 250U,
};

/* RCWL-9610 reports thousandths of a millimeter. Some revisions report millimeters. */
#ifndef HCSR04_COUNTS_PER_MM
#define HCSR04_COUNTS_PER_MM 1000U
#endif

static uint32_t s_last_command_ms = 0U - HCSR04_PERIOD_MS;
static bool s_waiting_for_measurement;

hcsr04_result_t Hcsr04_Poll(uint32_t now_ms, uint32_t *distance_mm, status_t *i2c_status)
{
    const uint32_t elapsed_ms = now_ms - s_last_command_ms;
    const uint32_t interval_ms = s_waiting_for_measurement ? HCSR04_CONVERSION_MS : HCSR04_PERIOD_MS;
    if (elapsed_ms < interval_ms)
    {
        return kHcsr04_Pending;
    }

    uint8_t command = HCSR04_MEASURE_COMMAND;
    uint8_t response[3];
    const bool reading = s_waiting_for_measurement;
    lpi2c_master_transfer_t transfer = {
        .flags = kLPI2C_TransferDefaultFlag,
        .slaveAddress = HCSR04_I2C_ADDRESS,
        .direction = reading ? kLPI2C_Read : kLPI2C_Write,
        .data = reading ? response : &command,
        .dataSize = reading ? sizeof(response) : sizeof(command),
    };

    if (!reading)
    {
        s_last_command_ms = now_ms;
    }
    const status_t status = BOARD_SensorI2cTransfer(LPI2C3_PERIPHERAL, &transfer);
    s_waiting_for_measurement = !reading && (status == kStatus_Success);
    if (status != kStatus_Success)
    {
        *i2c_status = status;
        return kHcsr04_I2cError;
    }
    if (!reading)
    {
        return kHcsr04_Pending;
    }

    const uint32_t raw = ((uint32_t)response[0] << 16U) |
                         ((uint32_t)response[1] << 8U) | (uint32_t)response[2];
    *distance_mm = (raw + HCSR04_COUNTS_PER_MM / 2U) / HCSR04_COUNTS_PER_MM;
    return kHcsr04_Distance;
}
