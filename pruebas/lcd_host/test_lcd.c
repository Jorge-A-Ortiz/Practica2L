#include "lcd.h"
#include "peripherals.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

LPI2C_Type test_bus;
uint32_t SystemCoreClock = 12000000U;
static lcd_test_callback_t callback;
static lpi2c_master_handle_t *active_handle;
static uint8_t *active_data;
static uint8_t saved_payload[12];
static bool force_busy;
static bool running;
static unsigned transfers;
static unsigned cells_written[32];
static uint8_t screen[32];
static size_t cursor;

void SDK_DelayAtLeastUs(uint32_t us, uint32_t clock)
{
    (void)us;
    (void)clock;
    assert(!running); /* No delay after initialization. */
}

static void decode(const uint8_t *data)
{
    assert((data[0] & 2U) == 0U && (data[3] & 2U) == 0U);
    assert(data[1] == (data[0] | 4U) && data[2] == data[0]);
    assert(data[4] == (data[3] | 4U) && data[5] == data[3]);
    uint8_t byte = (uint8_t)((data[0] & 0xF0U) | (data[3] >> 4U));
    if ((data[0] & 1U) != 0U)
    {
        assert(cursor < 32U);
        if (running)
        {
            assert(screen[cursor] != byte); /* Only changed characters. */
            ++cells_written[cursor];
        }
        screen[cursor++] = byte;
    }
    else if ((byte & 0x80U) != 0U)
    {
        unsigned address = byte & 0x7FU;
        cursor = address >= 0x40U ? 16U + address - 0x40U : address;
    }
    else
    {
        assert(!running); /* No display clear/off/reconfiguration during updates. */
        if (byte == 1U) { memset(screen, ' ', sizeof(screen)); cursor = 0U; }
    }
}

status_t BOARD_SensorI2cTransfer(LPI2C_Type *bus, lpi2c_master_transfer_t *xfer)
{
    assert(bus == &test_bus && !running);
    if (xfer->dataSize == 6U) { decode(xfer->data); }
    return kStatus_Success;
}

void LPI2C_MasterTransferCreateHandle(LPI2C_Type *bus, lpi2c_master_handle_t *handle,
                                      lcd_test_callback_t cb, void *user)
{
    assert(bus == &test_bus && user == NULL);
    active_handle = handle;
    callback = cb;
}

status_t LPI2C_MasterTransferNonBlocking(LPI2C_Type *bus, lpi2c_master_handle_t *handle,
                                        lpi2c_master_transfer_t *xfer)
{
    assert(bus == &test_bus && handle == active_handle && active_data == NULL);
    assert(xfer->dataSize == 12U);
    if (force_busy) { force_busy = false; return kStatus_LPI2C_Busy; }
    active_data = xfer->data;
    memcpy(saved_payload, active_data, sizeof(saved_payload));
    ++transfers;
    return kStatus_Success;
}

static void complete(status_t status)
{
    assert(active_data != NULL);
    assert(memcmp(active_data, saved_payload, sizeof(saved_payload)) == 0);
    if (status == kStatus_Success) { decode(active_data); decode(active_data + 6); }
    active_data = NULL;
    callback(&test_bus, active_handle, status, NULL);
}

static void drain(void)
{
    for (unsigned i = 0; i < 100U; ++i)
    {
        LCD_Poll();
        if (LCD_IsTransferInFlight()) { complete(kStatus_Success); }
        if (LCD_GetUpdateStatus() == kStatus_Success) { return; }
    }
    assert(!"LCD did not converge");
}

static void expect_line(size_t row, const char *text)
{
    size_t n = strlen(text);
    assert(n <= 16U && memcmp(screen + row * 16U, text, n) == 0);
    for (size_t i = n; i < 16U; ++i) { assert(screen[row * 16U + i] == ' '); }
}

int main(void)
{
    assert(LCD_Init() == kStatus_Success);
    running = true;
    expect_line(0, "SonarStep"); expect_line(1, "Modo: MANUAL");
    assert(LCD_QueueLines("SonarStep", "Modo: MANUAL") == kStatus_Success);
    drain(); assert(transfers == 0U);
    puts("PASS startup text and identical text: zero transfers");

    assert(LCD_QueueLines("T:+25.00C", "D:123.4cm") == kStatus_Success);
    drain(); expect_line(0, "T:+25.00C"); expect_line(1, "D:123.4cm");
    unsigned count = transfers;
    for (unsigned i = 0; i < 10U; ++i) {
        assert(LCD_QueueLines("T:+25.00C", "D:123.4cm") == kStatus_Success); drain();
    }
    assert(transfers == count);
    assert(LCD_QueueLines("T:+25.01C", "D:123.4cm") == kStatus_Success);
    drain(); assert(transfers == count + 1U);
    puts("PASS identical telemetry and one-character temperature change");

    assert(LCD_QueueLines("T:+25.01C", "D:---.-cm") == kStatus_Success);
    drain(); expect_line(1, "D:---.-cm");
    assert(LCD_QueueLines("T:+25.01C", "D:9.2cm") == kStatus_Success);
    drain(); expect_line(1, "D:9.2cm");
    puts("PASS lost distance, recovery, and trailing spaces");

    assert(LCD_QueueLines("T:+26.00C", "D:40.0cm") == kStatus_Success);
    LCD_Poll(); assert(LCD_IsTransferInFlight());
    assert(LCD_QueueLines("T:+27.00C", "D:---.-cm") == kStatus_Success);
    assert(LCD_QueueLines("T:+28.00C", "D:75.5cm") == kStatus_Success);
    LCD_Poll(); assert(LCD_GetUpdateStatus() == kStatus_LPI2C_Busy);
    complete(kStatus_Success); drain();
    expect_line(0, "T:+28.00C"); expect_line(1, "D:75.5cm");
    puts("PASS in-flight buffer preserved; newest reading wins");

    force_busy = true;
    assert(LCD_QueueLines("T:+20.00C", "D:---.-cm") == kStatus_Success);
    count = transfers; LCD_Poll();
    assert(!LCD_IsTransferInFlight() && transfers == count);
    assert(LCD_GetUpdateStatus() == kStatus_LPI2C_Busy);
    drain(); expect_line(0, "T:+20.00C"); expect_line(1, "D:---.-cm");
    puts("PASS I2C busy retry and 20 C fallback text");

    assert(LCD_QueueLines("T:+21.00C", "D:42.0cm") == kStatus_Success);
    LCD_Poll(); complete(kStatus_LPI2C_Nak); LCD_Poll();
    assert(LCD_GetUpdateStatus() == kStatus_LPI2C_Nak);
    count = transfers; LCD_Poll(); assert(transfers == count);
    puts("PASS failed LCD transfer is not marked displayed");
    return 0;
}
