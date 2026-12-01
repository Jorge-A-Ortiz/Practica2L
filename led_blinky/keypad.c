#include "keypad.h"

#include "fsl_clock.h"
#include "fsl_port.h"
#include "fsl_reset.h"
#include "keypad_pins.h"

#define MATRIX_SIZE 4U
#define DEBOUNCE_MS 20U

typedef struct
{
    GPIO_Type *gpio;
    uint32_t pin;
} keypad_pin_t;

static const keypad_pin_t s_rows[MATRIX_SIZE] = {
    {KEYPAD_R1_GPIO, KEYPAD_R1_PIN},
    {KEYPAD_R2_GPIO, KEYPAD_R2_PIN},
    {KEYPAD_R3_GPIO, KEYPAD_R3_PIN},
    {KEYPAD_R4_GPIO, KEYPAD_R4_PIN},
};
static const keypad_pin_t s_columns[MATRIX_SIZE] = {
    {KEYPAD_C1_GPIO, KEYPAD_C1_PIN},
    {KEYPAD_C2_GPIO, KEYPAD_C2_PIN},
    {KEYPAD_C3_GPIO, KEYPAD_C3_PIN},
    {KEYPAD_C4_GPIO, KEYPAD_C4_PIN},
};
static const char s_keys[] = "123A456B789C*0#D";

static unsigned s_row;
static uint32_t s_frame;
static uint32_t s_candidate;
static uint32_t s_candidate_since;
static uint32_t s_stable;

void Keypad_Init(void)
{
    const port_pin_config_t row_port = {.mux = kPORT_MuxAlt0, .openDrainEnable = kPORT_OpenDrainEnable};
    const port_pin_config_t col_port = {
        .mux = kPORT_MuxAlt0,
        .pullSelect = kPORT_PullUp,
        .inputBuffer = kPORT_InputBufferEnable,
    };
    const gpio_pin_config_t output = {.pinDirection = kGPIO_DigitalOutput, .outputLogic = 1U};
    const gpio_pin_config_t input = {.pinDirection = kGPIO_DigitalInput};

    CLOCK_EnableClock(kCLOCK_GateGPIO2);
    CLOCK_EnableClock(kCLOCK_GateGPIO3);
    CLOCK_EnableClock(kCLOCK_GatePORT2);
    CLOCK_EnableClock(kCLOCK_GatePORT3);
    RESET_ReleasePeripheralReset(kGPIO2_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kPORT2_RST_SHIFT_RSTn);

    for (unsigned i = 0U; i < MATRIX_SIZE; ++i)
    {
        const keypad_pin_t row = s_rows[i];
        const keypad_pin_t col = s_columns[i];
        PORT_SetPinConfig(row.gpio == GPIO2 ? PORT2 : PORT3, row.pin, &row_port);
        GPIO_PinInit(row.gpio, row.pin, &output);
        PORT_SetPinConfig(PORT3, col.pin, &col_port);
        GPIO_PinInit(col.gpio, col.pin, &input);
    }

    /* Open-drain rows are high impedance until driven low for scanning. */
    GPIO_PinWrite(s_rows[0].gpio, s_rows[0].pin, 0U);
}

char Keypad_Poll(uint32_t now_ms)
{
    for (unsigned col = 0U; col < MATRIX_SIZE; ++col)
    {
        if (GPIO_PinRead(s_columns[col].gpio, s_columns[col].pin) == 0U)
        {
            s_frame |= 1UL << (s_row * MATRIX_SIZE + col);
        }
    }

    GPIO_PinWrite(s_rows[s_row].gpio, s_rows[s_row].pin, 1U);
    s_row = (s_row + 1U) % MATRIX_SIZE;
    GPIO_PinWrite(s_rows[s_row].gpio, s_rows[s_row].pin, 0U);
    if (s_row != 0U)
    {
        return '\0';
    }

    const uint32_t sample = s_frame;
    s_frame = 0U;
    if (sample != s_candidate)
    {
        s_candidate = sample;
        s_candidate_since = now_ms;
        return '\0';
    }

    /* Treat multiple closures as ambiguous on a keypad without diodes. */
    if (sample == s_stable || now_ms - s_candidate_since < DEBOUNCE_MS ||
        (sample & (sample - 1U)) != 0U)
    {
        return '\0';
    }

    const uint32_t new_key = sample & ~s_stable;
    s_stable = sample;
    for (unsigned i = 0U; i < MATRIX_SIZE * MATRIX_SIZE; ++i)
    {
        if (new_key == (1UL << i))
        {
            return s_keys[i];
        }
    }
    return '\0';
}
