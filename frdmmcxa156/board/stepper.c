#include "stepper.h"

#include "fsl_clock.h"
#include "fsl_gpio.h"
#include "fsl_port.h"

enum
{
    IN1_PIN = 16U, /* J1-7 */
    IN2_PIN = 15U, /* J1-9 */
    IN3_PIN = 14U, /* J1-11 */
    IN4_PIN = 13U, /* J1-13 */
    IN1 = 1U << IN1_PIN,
    IN2 = 1U << IN2_PIN,
    IN3 = 1U << IN3_PIN,
    IN4 = 1U << IN4_PIN,
    PHASE_MASK = IN1 | IN2 | IN3 | IN4,
    HALF_STEPS_PER_REVOLUTION = 4096U,
    STEP_INTERVAL_MS = 6U,
};

static const uint32_t s_halfSteps[] = {
    IN1, IN1 | IN2, IN2, IN2 | IN3, IN3, IN3 | IN4, IN4, IN4 | IN1,
};

#define HALF_STEP_COUNT (sizeof(s_halfSteps) / sizeof(s_halfSteps[0]))

static uint32_t s_phase;
static volatile uint32_t s_position;
static volatile uint32_t s_target;
static uint32_t s_ticksUntilStep;

void Stepper_Init(void)
{
    const port_pin_config_t port_config = {.mux = kPORT_MuxAlt0};
    const gpio_pin_config_t output_config = {.pinDirection = kGPIO_DigitalOutput, .outputLogic = 0U};
    static const uint32_t pins[] = {IN1_PIN, IN2_PIN, IN3_PIN, IN4_PIN};

    CLOCK_EnableClock(kCLOCK_GatePORT3);
    CLOCK_EnableClock(kCLOCK_GateGPIO3);
    for (size_t i = 0U; i < sizeof(pins) / sizeof(pins[0]); ++i)
    {
        GPIO_PinInit(GPIO3, pins[i], &output_config);
        PORT_SetPinConfig(PORT3, pins[i], &port_config);
    }
}

bool Stepper_Goto(uint32_t degrees)
{
    if (degrees > STEPPER_MAX_ANGLE_DEGREES)
    {
        return false;
    }

    /* At startup both counters are zero. The shaft must start at the physical zero. */
    s_target = (degrees * HALF_STEPS_PER_REVOLUTION + 180U) / 360U;
    return true;
}

uint32_t Stepper_GetAngleDegrees(void)
{
    /* Single aligned 32-bit snapshot of the position written by the timer ISR. */
    const uint32_t steps = s_position;
    return (steps * 360U + HALF_STEPS_PER_REVOLUTION / 2U) / HALF_STEPS_PER_REVOLUTION;
}

void Stepper_Tick(void)
{
    const bool was_stepping = s_ticksUntilStep != 0U;
    if (was_stepping && --s_ticksUntilStep != 0U)
    {
        return;
    }

    const uint32_t target = s_target;
    if (s_position == target)
    {
        if (was_stepping)
        {
            GPIO_PortClear(GPIO3, PHASE_MASK);
        }
        return;
    }

    const bool forward = s_position < target;
    const uint32_t advance = forward ? 1U : HALF_STEP_COUNT - 1U;
    s_phase = (s_phase + advance) % HALF_STEP_COUNT;
    const uint32_t outputs = s_halfSteps[s_phase];
    GPIO_PortClear(GPIO3, PHASE_MASK & ~outputs);
    GPIO_PortSet(GPIO3, outputs);
    s_position = forward ? s_position + 1U : s_position - 1U;
    s_ticksUntilStep = STEP_INTERVAL_MS;
}
