#include "p3t1755.h"
#include "fsl_lpi2c.h"
#include "peripherals.h"

#define TEMPERATURE_PERIOD_MS 50U
#define TEMPERATURE_TIMEOUT_MS 3U

static uint8_t s_data[2];
static uint32_t s_started_ms;
static bool s_has_started;
static bool s_pending;
static volatile bool s_done;
static volatile status_t s_status;

static void Complete(LPI2C_Type *base, lpi2c_master_handle_t *handle,
                     status_t status, void *user_data)
{
    (void)base;
    (void)handle;
    (void)user_data;
    s_status = status;
    s_done = true;
}

void P3T1755_Init(void)
{
    NVIC_SetPriority(LPI2C0_IRQn, 3U);
    LPI2C_MasterTransferCreateHandle(LPI2C0_PERIPHERAL, &LPI2C0_masterHandle, Complete, NULL);
}

bool P3T1755_Poll(uint32_t now_ms, float *temperature_c, status_t *status)
{
    const uint32_t elapsed = now_ms - s_started_ms;
    if (s_pending)
    {
        const uint32_t irq_state = DisableGlobalIRQ();
        if (!s_done && elapsed < TEMPERATURE_TIMEOUT_MS)
        {
            EnableGlobalIRQ(irq_state);
            return false;
        }
        if (s_done)
        {
            *status = s_status;
        }
        else
        {
            /* The SDK abort clears IRQs and FIFOs and queues STOP without waiting. */
            LPI2C_MasterTransferAbort(LPI2C0_PERIPHERAL, &LPI2C0_masterHandle);
            *status = kStatus_LPI2C_Timeout;
        }
        s_pending = false;
        EnableGlobalIRQ(irq_state);
        if (*status == kStatus_Success)
        {
            /* The temperature register holds signed 12-bit two's complement. */
            const uint16_t bits = ((uint16_t)s_data[0] << 4U) | ((uint16_t)s_data[1] >> 4U);
            const int32_t raw = (bits & 0x800U) != 0U ? (int32_t)bits - 4096 : (int32_t)bits;
            *temperature_c = (float)raw * 0.0625f;
        }
        return true;
    }

    if (s_has_started && elapsed < TEMPERATURE_PERIOD_MS)
    {
        return false;
    }

    /* Write the temperature pointer and read two bytes with a repeated START. */
    lpi2c_master_transfer_t transfer = {
        .flags = kLPI2C_TransferDefaultFlag,
        .slaveAddress = P3T1755_I2C_ADDRESS,
        .direction = kLPI2C_Read,
        .subaddress = 0U,
        .subaddressSize = 1U,
        .data = s_data,
        .dataSize = sizeof(s_data),
    };
    s_has_started = true;
    s_started_ms = now_ms;
    s_done = false;
    *status = LPI2C_MasterTransferNonBlocking(LPI2C0_PERIPHERAL, &LPI2C0_masterHandle, &transfer);
    s_pending = *status == kStatus_Success;
    return !s_pending;
}
