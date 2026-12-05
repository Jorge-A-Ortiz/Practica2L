#include "lcd.h"
#include "peripherals.h"
#include "fsl_lpi2c.h"
#include "fsl_gpio.h"
#include "fsl_port.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* Typical PCF8574/PCF8574A backpack mapping; verify on the actual module.
 * P0=RS, P1=RW (always zero), P2=E, P3=backlight, P4-P7=D4-D7. */
#define LCD_RS 0x01U
#define LCD_E  0x04U
#define LCD_BL 0x08U
#define LCD_COLS 16U
#define LCD_CELLS (2U * LCD_COLS)
#define LCD_SCL_PIN 27U
#define LCD_SDA_PIN 28U

static uint8_t s_address = 0x27U;
static bool s_ready;
static lpi2c_master_handle_t s_handle;
/* Desired text is replaceable; the shadow is confirmed by the I2C callback.
 * The in-flight byte and payload must remain unchanged until completion. */
static uint8_t s_desired[LCD_CELLS];
static uint8_t s_displayed[LCD_CELLS];
static uint8_t s_payload[12];
static size_t s_next_cell;
static size_t s_active_cell;
static uint8_t s_active_value;
static bool s_completion_pending;
static status_t s_update_error = kStatus_Success;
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
    return LPI2C_MasterTransferBlocking(LPI2C3_PERIPHERAL, &transfer);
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

static void LCD_CopyLine(uint8_t *dest, const char *text)
{
    for (size_t i = 0U; i < LCD_COLS; ++i)
    {
        dest[i] = (*text != '\0') ? (uint8_t)*text++ : (uint8_t)' ';
    }
}

/* Boot-only bus clear on the LCD's dedicated I2C segment. */
static void LCD_RecoverBus(void)
{
    const uint32_t pin_mask = (1UL << LCD_SCL_PIN) | (1UL << LCD_SDA_PIN);
    const uint32_t scl_config = PORT3->PCR[LCD_SCL_PIN];
    const uint32_t sda_config = PORT3->PCR[LCD_SDA_PIN];
    const uint32_t direction = GPIO3->PDDR;
    const gpio_pin_config_t released = {.pinDirection = kGPIO_DigitalOutput, .outputLogic = 1U};
    const port_pin_config_t gpio_config = {
        .mux = kPORT_MuxAlt0,
        .inputBuffer = kPORT_InputBufferEnable,
        .openDrainEnable = kPORT_OpenDrainEnable,
    };

    LPI2C_MasterEnable(LPI2C3_PERIPHERAL, false);
    GPIO_PinInit(GPIO3, LCD_SCL_PIN, &released);
    GPIO_PinInit(GPIO3, LCD_SDA_PIN, &released);
    PORT_SetPinConfig(PORT3, LCD_SCL_PIN, &gpio_config);
    PORT_SetPinConfig(PORT3, LCD_SDA_PIN, &gpio_config);
    LCD_Delay(10U);

    for (unsigned pulse = 0U; pulse < 9U &&
         GPIO_PinRead(GPIO3, LCD_SCL_PIN) != 0U && GPIO_PinRead(GPIO3, LCD_SDA_PIN) == 0U; ++pulse)
    {
        GPIO_PinWrite(GPIO3, LCD_SCL_PIN, 0U);
        LCD_Delay(5U);
        GPIO_PinWrite(GPIO3, LCD_SCL_PIN, 1U);
        LCD_Delay(5U);
    }

    if (GPIO_PinRead(GPIO3, LCD_SCL_PIN) != 0U && GPIO_PinRead(GPIO3, LCD_SDA_PIN) != 0U)
    {
        GPIO_PinWrite(GPIO3, LCD_SCL_PIN, 0U);
        GPIO_PinWrite(GPIO3, LCD_SDA_PIN, 0U);
        LCD_Delay(5U);
        GPIO_PinWrite(GPIO3, LCD_SCL_PIN, 1U);
        LCD_Delay(5U);
        GPIO_PinWrite(GPIO3, LCD_SDA_PIN, 1U);
    }

    PORT3->PCR[LCD_SCL_PIN] = scl_config;
    PORT3->PCR[LCD_SDA_PIN] = sda_config;
    GPIO3->PDDR = (GPIO3->PDDR & ~pin_mask) | (direction & pin_mask);
}

static status_t LCD_Probe(void)
{
    uint8_t idle = LCD_BL;
    /* Probe factory addresses first, then cover the PCF8574 and PCF8574A straps. */
    static const uint8_t addresses[] = {
        0x27U, 0x3FU, 0x20U, 0x21U, 0x22U, 0x23U, 0x24U, 0x25U, 0x26U,
        0x38U, 0x39U, 0x3AU, 0x3BU, 0x3CU, 0x3DU, 0x3EU,
    };
    status_t result = kStatus_LPI2C_Nak;
    for (size_t i = 0U; i < sizeof(addresses) && result == kStatus_LPI2C_Nak; ++i)
    {
        s_address = addresses[i];
        result = LCD_Transfer(&idle, 1U);
    }
    return result;
}

static status_t LCD_StartPanel(void)
{
    status_t result;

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
    if (result != kStatus_Success)
    {
        return result;
    }

    return kStatus_Success;
}

status_t LCD_Init(void)
{
    s_ready = false;
    LCD_Delay(50000U);

    status_t result = kStatus_Fail;
    for (unsigned attempt = 0U; attempt < 3U; ++attempt)
    {
        if (attempt != 0U)
        {
            /* Recover the controller after arbitration loss or a partial command. */
            LCD_RecoverBus();
            lpi2c_master_config_t config = LPI2C3_masterConfig;
            if (attempt == 2U)
            {
                config.baudRate_Hz = 50000U;
            }
            LPI2C_MasterInit(LPI2C3_PERIPHERAL, &config, LPI2C3_CLOCK_FREQ);
            LCD_Delay(2000U);
        }

        result = LCD_Probe();
        if (result == kStatus_Success)
        {
            result = LCD_StartPanel();
            if (result == kStatus_Success)
            {
                break;
            }
        }
    }
    if (result != kStatus_Success)
    {
        return result;
    }

    /* Keep display updates below the motor clock and emergency stop. */
    NVIC_SetPriority(LPI2C3_IRQn, 3U);
    LPI2C_MasterTransferCreateHandle(LPI2C3_PERIPHERAL, &s_handle, LCD_Complete, NULL);
    LCD_CopyLine(s_displayed, "SonarStep");
    LCD_CopyLine(&s_displayed[LCD_COLS], "");
    LCD_CopyLine(s_desired, "SonarStep");
    LCD_CopyLine(&s_desired[LCD_COLS], "");
    s_next_cell = 0U;
    s_completion_pending = false;
    s_update_error = kStatus_Success;
    s_transfer_status = kStatus_Success;
    s_in_flight = false;
    s_ready = true;
    return kStatus_Success;
}

/* Main-loop only: each request replaces the desired text, even during I2C. */
status_t LCD_QueueLines(const char *line1, const char *line2)
{
    if (!s_ready || line1 == NULL || line2 == NULL)
    {
        return kStatus_Fail;
    }
    LCD_CopyLine(s_desired, line1);
    LCD_CopyLine(&s_desired[LCD_COLS], line2);
    return s_update_error;
}

static bool LCD_HasChanges(void)
{
    for (size_t i = 0U; i < LCD_CELLS; ++i)
    {
        if (s_desired[i] != s_displayed[i])
        {
            return true;
        }
    }
    return false;
}

void LCD_Poll(void)
{
    if (!s_ready || s_in_flight || s_update_error != kStatus_Success)
    {
        return;
    }

    if (s_completion_pending)
    {
        s_completion_pending = false;
        if (s_transfer_status != kStatus_Success)
        {
            /* A partial HD44780 write may lose nibble synchronization.
             * Stop rather than treat unconfirmed characters as displayed.
             * A fresh LCD_Init is required after a failed transaction. */
            s_update_error = s_transfer_status;
            return;
        }
        s_displayed[s_active_cell] = s_active_value;
        s_next_cell = (s_active_cell + 1U) % LCD_CELLS;
    }

    /* Round-robin search avoids starving either line. No transfer at all
     * for identical text; no clear-display or display-off commands here. */
    for (size_t offset = 0U; offset < LCD_CELLS; ++offset)
    {
        const size_t cell = (s_next_cell + offset) % LCD_CELLS;
        if (s_desired[cell] == s_displayed[cell])
        {
            continue;
        }
        const uint8_t address = (uint8_t)((cell < LCD_COLS ? 0x80U : 0xC0U) +
                                          (cell % LCD_COLS));
        s_active_cell = cell;
        s_active_value = s_desired[cell];
        /* Address and character in one asynchronous transaction so the
         * ultrasonic sensor can use LPI2C3 between LCD transactions. */
        LCD_Encode(address, 0U, &s_payload[0]);
        LCD_Encode(s_active_value, LCD_RS, &s_payload[6]);
        lpi2c_master_transfer_t transfer = LCD_TransferConfig(s_payload, sizeof(s_payload));
        s_completion_pending = true;
        s_in_flight = true;
        const status_t result = LPI2C_MasterTransferNonBlocking(LPI2C3_PERIPHERAL, &s_handle, &transfer);
        if (result != kStatus_Success)
        {
            s_in_flight = false;
            s_completion_pending = false;
            /* If the hardware was busy, retain desired text and try again
             * on the next tick. Other errors need explicit reinitialization. */
            if (result != kStatus_LPI2C_Busy)
            {
                s_update_error = result;
            }
        }
        return;
    }
}

bool LCD_IsTransferInFlight(void)
{
    return s_in_flight;
}

status_t LCD_GetUpdateStatus(void)
{
    if (!s_ready)
    {
        return kStatus_Fail;
    }
    if (s_update_error != kStatus_Success)
    {
        return s_update_error;
    }
    if (s_in_flight || s_completion_pending || LCD_HasChanges())
    {
        return kStatus_LPI2C_Busy;
    }
    return kStatus_Success;
}
