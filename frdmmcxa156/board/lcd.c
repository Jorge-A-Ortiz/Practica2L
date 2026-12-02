#include "lcd.h"
#include "fsl_clock.h"
#include "clock_config.h"
#include "fsl_lpi2c.h"
#include "fsl_port.h"
#include "fsl_reset.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* Typical PCF8574/PCF8574A backpack mapping; verify on the actual module.
 * P0=RS, P1=RW (always zero), P2=E, P3=backlight, P4-P7=D4-D7. */
#define LCD_RS 0x01U
#define LCD_E  0x04U
#define LCD_BL 0x08U
#define LCD_COLS 16U
#define LCD_FRAME_BYTES (2U * (LCD_COLS + 1U))

static uint8_t s_address = 0x27U;
static bool s_ready;
static lpi2c_master_handle_t s_handle;
static uint8_t s_frame[LCD_FRAME_BYTES];
static uint8_t s_payload[6];
static size_t s_index = LCD_FRAME_BYTES;
static volatile bool s_in_flight;
static volatile status_t s_transfer_status = kStatus_Success;

static void LCD_Delay(uint32_t us)
{
    SDK_DelayAtLeastUs(us, SystemCoreClock);
}

static lpi2c_master_transfer_t LCD_TransferConfig(uint8_t *data, size_t size)
{
    lpi2c_master_transfer_t transfer = {0};
    transfer.slaveAddress = s_address;
    transfer.direction = kLPI2C_Write;
    transfer.data = data;
    transfer.dataSize = size;
    transfer.flags = kLPI2C_TransferDefaultFlag;
    return transfer;
}

static status_t LCD_Transfer(uint8_t *data, size_t size)
{
    lpi2c_master_transfer_t transfer = LCD_TransferConfig(data, size);
    return LPI2C_MasterTransferBlocking(LPI2C3, &transfer);
}

static void LCD_Encode(uint8_t byte, uint8_t rs, uint8_t data[6])
{
    const uint8_t hi = (uint8_t)((byte & 0xF0U) | LCD_BL | rs);
    const uint8_t lo = (uint8_t)(((byte << 4U) & 0xF0U) | LCD_BL | rs);
    data[0] = hi;
    data[1] = (uint8_t)(hi | LCD_E);
    data[2] = hi;
    data[3] = lo;
    data[4] = (uint8_t)(lo | LCD_E);
    data[5] = lo;
}

static status_t LCD_Nibble(uint8_t nibble)
{
    const uint8_t value = (uint8_t)((nibble << 4U) | LCD_BL);
    uint8_t data[] = {value, (uint8_t)(value | LCD_E), value};
    return LCD_Transfer(data, sizeof(data));
}

static status_t LCD_Byte(uint8_t byte, uint8_t rs)
{
    uint8_t data[6];
    LCD_Encode(byte, rs, data);
    const status_t result = LCD_Transfer(data, sizeof(data));
    LCD_Delay(50U);
    return result;
}

static status_t LCD_Text(const char *text)
{
    while (*text != '\0')
    {
        const status_t result = LCD_Byte((uint8_t)*text++, LCD_RS);
        if (result != kStatus_Success)
        {
            return result;
        }
    }
    return kStatus_Success;
}

static void LCD_Complete(LPI2C_Type *base, lpi2c_master_handle_t *handle,
                         status_t status, void *user_data)
{
    (void)base;
    (void)handle;
    (void)user_data;
    s_transfer_status = status;
    s_in_flight = false;
}

status_t LCD_Init(void)
{
    /* The peripheral implements open-drain I2C. External pull-ups and
     * a bidirectional level shifter are required for a 5 V backpack. */
    const port_pin_config_t pins = {
        .mux = kPORT_MuxAlt2,
        .openDrainEnable = kPORT_OpenDrainDisable,
        .inputBuffer = kPORT_InputBufferEnable,
    };
    lpi2c_master_config_t config;
    s_ready = false;
    CLOCK_EnableClock(kCLOCK_GatePORT3);
    /* PORT3 is already out of reset. Do not reset the keypad or LED. */
    PORT_SetPinConfig(PORT3, 27U, &pins); /* J5-5 SCL */
    PORT_SetPinConfig(PORT3, 28U, &pins); /* J5-6 SDA */
    CLOCK_SetClockDiv(kCLOCK_DivLPI2C3, 1U);
    CLOCK_AttachClk(kFRO12M_to_LPI2C3);
    RESET_ReleasePeripheralReset(kLPI2C3_RST_SHIFT_RSTn);
    LPI2C_MasterGetDefaultConfig(&config);
    config.baudRate_Hz = 100000U;
    config.pinConfig = kLPI2C_2PinOpenDrain;
    config.pinLowTimeout_ns = 2000000U;
    LPI2C_MasterInit(LPI2C3, &config, BOARD_BOOTCLOCKFRO12M_FRO_12M_CLOCK);

    LCD_Delay(50000U);
    uint8_t idle = LCD_BL;
    s_address = 0x27U;
    status_t result = LCD_Transfer(&idle, 1U);
    if (result == kStatus_LPI2C_Nak)
    {
        s_address = 0x3FU;
        result = LCD_Transfer(&idle, 1U);
    }
    if (result != kStatus_Success)
    {
        return result;
    }

    /* Force the known reset state, then select 4-bit operation. */
    static const uint8_t nibbles[] = {3U, 3U, 3U, 2U};
    static const uint32_t waits[] = {5000U, 150U, 150U, 150U};
    for (size_t i = 0U; i < sizeof(nibbles); ++i)
    {
        result = LCD_Nibble(nibbles[i]);
        if (result != kStatus_Success)
        {
            return result;
        }
        LCD_Delay(waits[i]);
    }

    /* 4 bits / 2 lines / display off / clear / increment / display on. */
    static const uint8_t commands[] = {0x28U, 0x08U, 0x01U, 0x06U, 0x0CU, 0x80U};
    for (size_t i = 0U; i < sizeof(commands); ++i)
    {
        result = LCD_Byte(commands[i], 0U);
        if (result != kStatus_Success)
        {
            return result;
        }
        if (commands[i] == 0x01U)
        {
            LCD_Delay(2000U);
        }
    }

    result = LCD_Text("SonarStep");
    if (result == kStatus_Success)
    {
        result = LCD_Byte(0xC0U, 0U);
    }
    if (result == kStatus_Success)
    {
        result = LCD_Text("Modo: MANUAL");
    }
    if (result != kStatus_Success)
    {
        return result;
    }

    /* Future display updates use interrupts rather than blocking delays. */
    LPI2C_MasterTransferCreateHandle(LPI2C3, &s_handle, LCD_Complete, NULL);
    s_index = LCD_FRAME_BYTES;
    s_transfer_status = kStatus_Success;
    s_in_flight = false;
    s_ready = true;
    return kStatus_Success;
}

static void LCD_CopyLine(uint8_t *dest, const char *text)
{
    for (size_t i = 0U; i < LCD_COLS; ++i)
    {
        dest[i] = (*text != '\0') ? (uint8_t)*text++ : (uint8_t)' ';
    }
}

status_t LCD_QueueLines(const char *line1, const char *line2)
{
    if (!s_ready || line1 == NULL || line2 == NULL)
    {
        return kStatus_Fail;
    }
    if (s_in_flight || s_index < LCD_FRAME_BYTES)
    {
        return kStatus_LPI2C_Busy;
    }
    s_frame[0] = 0x80U;
    LCD_CopyLine(&s_frame[1], line1);
    s_frame[LCD_COLS + 1U] = 0xC0U;
    LCD_CopyLine(&s_frame[LCD_COLS + 2U], line2);
    s_transfer_status = kStatus_Success;
    s_index = 0U;
    return kStatus_Success;
}

void LCD_Poll(void)
{
    if (!s_ready || s_in_flight || s_index >= LCD_FRAME_BYTES)
    {
        return;
    }
    if (s_transfer_status != kStatus_Success)
    {
        s_index = LCD_FRAME_BYTES;
        return;
    }
    const uint8_t rs = (s_index == 0U || s_index == LCD_COLS + 1U) ? 0U : LCD_RS;
    LCD_Encode(s_frame[s_index], rs, s_payload);
    lpi2c_master_transfer_t transfer = LCD_TransferConfig(s_payload, sizeof(s_payload));
    s_in_flight = true;
    const status_t result = LPI2C_MasterTransferNonBlocking(LPI2C3, &s_handle, &transfer);
    if (result != kStatus_Success)
    {
        s_transfer_status = result;
        s_in_flight = false;
        s_index = LCD_FRAME_BYTES;
        return;
    }
    ++s_index;
}

status_t LCD_GetUpdateStatus(void)
{
    if (!s_ready)
    {
        return kStatus_Fail;
    }
    if (s_in_flight || s_index < LCD_FRAME_BYTES)
    {
        return kStatus_LPI2C_Busy;
    }
    return s_transfer_status;
}
