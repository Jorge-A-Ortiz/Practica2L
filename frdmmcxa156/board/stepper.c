#include "stepper.h"
#include "board.h"
#include "fsl_common.h"

#include "fsl_clock.h"
#include "fsl_gpio.h"
#include "fsl_port.h"
#include "fsl_reset.h"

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
    DEFAULT_STEPS_PER_REVOLUTION = 4096U,
    MANUAL_STEP_INTERVAL_MS = 6U,
    SCAN_STEP_INTERVAL_MS = 4U,
};

static const uint32_t s_halfSteps[] = {
    IN1, IN1 | IN2, IN2, IN2 | IN3, IN3, IN3 | IN4, IN4, IN4 | IN1,
};

#define HALF_STEP_COUNT (sizeof(s_halfSteps) / sizeof(s_halfSteps[0]))

static uint32_t s_phase;
static volatile uint32_t s_position;
static volatile uint32_t s_stepsPerRevolution = DEFAULT_STEPS_PER_REVOLUTION;
static volatile uint32_t s_target;
static volatile uint32_t s_moveStart;
static volatile uint32_t s_ticksUntilStep;
static volatile uint32_t s_cruiseIntervalMs = MANUAL_STEP_INTERVAL_MS;
static volatile bool s_faultStopped;
static volatile uint32_t s_elapsedMs;
static volatile uint32_t s_lastSw2IrqMs;
static volatile bool s_sw2IrqSeen;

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

/* Call from a critical section shared with the step timer. */
static void CancelMotion(void)
{
    GPIO_PortClear(GPIO3, PHASE_MASK);
    s_target = s_position;
    s_ticksUntilStep = 0U;
}

void Stepper_Stop(void)
{
    const uint32_t primask = DisableGlobalIRQ();
    CancelMotion();
    EnableGlobalIRQ(primask);
}

void Stepper_StopForFault(void)
{
    const uint32_t primask = DisableGlobalIRQ();
    s_faultStopped = true;
    CancelMotion();
    EnableGlobalIRQ(primask);
}

bool Stepper_IsFaultStopped(void)
{
    return s_faultStopped;
}

bool Stepper_ClearFault(void)
{
    const uint32_t mask = 1UL << BOARD_SW2_GPIO_PIN;
    const uint32_t primask = DisableGlobalIRQ();
    const bool released = GPIO_PinRead(BOARD_SW2_GPIO, BOARD_SW2_GPIO_PIN) != 0U &&
                          (GPIO_GpioGetInterruptFlags(BOARD_SW2_GPIO) & mask) == 0U;
    if (released)
    {
        s_faultStopped = false;
        s_sw2IrqSeen = false;
    }
    EnableGlobalIRQ(primask);
    return released;
}

void BOARD_SW2_IRQ_HANDLER(void)
{
    const uint32_t mask = 1UL << BOARD_SW2_GPIO_PIN;
    if ((GPIO_GpioGetInterruptFlags(BOARD_SW2_GPIO) & mask) != 0U)
    {
        GPIO_GpioClearInterruptFlags(BOARD_SW2_GPIO, mask);
        const uint32_t now = s_elapsedMs;
        if (!s_sw2IrqSeen || ((now - s_lastSw2IrqMs) >= 50U))
        {
            s_lastSw2IrqMs = now;
            s_sw2IrqSeen = true;
            Stepper_StopForFault();
        }
    }
    SDK_ISR_EXIT_BARRIER;
}

void Stepper_InitEmergencyStop(void)
{
    /* Call after Hcsr04_Init, which configures the other pin on PORT1. */
    const port_pin_config_t portConfig = {
        .mux = kPORT_MuxAlt0,
        .pullSelect = kPORT_PullUp,
        .inputBuffer = kPORT_InputBufferEnable,
    };
    const gpio_pin_config_t inputConfig = {
        .pinDirection = kGPIO_DigitalInput,
        .outputLogic = 0U,
    };
    const uint32_t mask = 1UL << BOARD_SW2_GPIO_PIN;

    CLOCK_EnableClock(kCLOCK_GatePORT1);
    CLOCK_EnableClock(kCLOCK_GateGPIO1);
    RESET_ReleasePeripheralReset(kPORT1_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kGPIO1_RST_SHIFT_RSTn);

    s_elapsedMs = 0U;
    s_lastSw2IrqMs = 0U;
    s_sw2IrqSeen = false;
    DisableIRQ(BOARD_SW2_IRQ);
    PORT_SetPinConfig(PORT1, BOARD_SW2_GPIO_PIN, &portConfig);
    GPIO_PinInit(BOARD_SW2_GPIO, BOARD_SW2_GPIO_PIN, &inputConfig);
    GPIO_SetPinInterruptConfig(BOARD_SW2_GPIO, BOARD_SW2_GPIO_PIN, kGPIO_InterruptStatusFlagDisabled);
    GPIO_GpioClearInterruptFlags(BOARD_SW2_GPIO, mask);
    NVIC_ClearPendingIRQ(BOARD_SW2_IRQ);
    /* SW2 is active low. Priority 0 is higher than CTIMER0's priority 2. */
    NVIC_SetPriority(BOARD_SW2_IRQ, 0U);
    GPIO_SetPinInterruptConfig(BOARD_SW2_GPIO, BOARD_SW2_GPIO_PIN, kGPIO_InterruptFallingEdge);
    /* A button already held at startup must also prevent motion. */
    if (GPIO_PinRead(BOARD_SW2_GPIO, BOARD_SW2_GPIO_PIN) == 0U)
    {
        Stepper_StopForFault();
    }
    EnableIRQ(BOARD_SW2_IRQ);
}

uint32_t Stepper_GetStepsPerRevolution(void)
{
    return s_stepsPerRevolution;
}

bool Stepper_SetStepsPerRevolution(uint32_t stepsPerRevolution)
{
    if (stepsPerRevolution < STEPPER_MIN_STEPS_PER_REVOLUTION ||
        stepsPerRevolution > STEPPER_MAX_STEPS_PER_REVOLUTION)
    {
        return false;
    }
    const uint32_t primask = DisableGlobalIRQ();
    const bool idle = !s_faultStopped && s_position == s_target && s_ticksUntilStep == 0U;
    if (idle) s_stepsPerRevolution = stepsPerRevolution;
    EnableGlobalIRQ(primask);
    return idle;
}

/* Half-step periods for acceleration, mirrored when approaching the target. */
static const uint8_t s_rampIntervalsMs[] = {8U, 7U, 6U, 5U};

static uint32_t ProfileInterval(uint32_t position, uint32_t target)
{
    const uint32_t start = s_moveStart;
    const uint32_t traveled = (position >= start ? position - start : start - position) - 1U;
    const uint32_t remaining = position <= target ? target - position : position - target;
    const uint32_t brakeIndex = remaining - 1U;
    const uint32_t index = traveled < brakeIndex ? traveled : brakeIndex;
    const uint32_t cruise = s_cruiseIntervalMs;
    if (index >= sizeof(s_rampIntervalsMs) / sizeof(s_rampIntervalsMs[0]))
    {
        return cruise;
    }

    const uint32_t rampInterval = s_rampIntervalsMs[index];
    return rampInterval > cruise ? rampInterval : cruise;
}

static bool SetTarget(uint32_t degrees, uint32_t intervalMs)
{
    if (degrees > STEPPER_MAX_ANGLE_DEGREES)
    {
        return false;
    }

    /* Serialize target publication with the SW2 ISR. */
    const uint32_t primask = DisableGlobalIRQ();
    const bool accepted = !s_faultStopped;
    if (accepted)
    {
        /* The shaft must start at the physical zero. */
        const uint32_t target = (degrees * s_stepsPerRevolution + 180U) / 360U;
        const uint32_t position = s_position;
        if (target != s_target || intervalMs != s_cruiseIntervalMs)
        {
            const bool reversing = (target > position && s_target < position) ||
                                   (target < position && s_target > position);
            if (reversing && s_ticksUntilStep != 0U)
            {
                s_ticksUntilStep = s_rampIntervalsMs[0];
            }
            s_moveStart = position;
            s_target = target;
            s_cruiseIntervalMs = intervalMs;
        }
    }
    EnableGlobalIRQ(primask);
    return accepted;
}

bool Stepper_Goto(uint32_t degrees)
{
    return SetTarget(degrees, MANUAL_STEP_INTERVAL_MS);
}

bool Stepper_GotoScanPoint(uint32_t degrees)
{
    return SetTarget(degrees, SCAN_STEP_INTERVAL_MS);
}

bool Stepper_HasReachedTarget(void)
{
    const uint32_t primask = DisableGlobalIRQ();
    const bool ready = !s_faultStopped && s_position == s_target && s_ticksUntilStep == 0U;
    EnableGlobalIRQ(primask);
    return ready;
}

uint32_t Stepper_GetAngleDegrees(void)
{
    /* Single aligned 32-bit snapshot of the position written by the timer ISR. */
    const uint32_t steps = s_position;
    return (steps * 360U + s_stepsPerRevolution / 2U) / s_stepsPerRevolution;
}

void Stepper_Tick(void)
{
    ++s_elapsedMs;
    /* The check and coil writes must be indivisible relative to SW2.
     * If SW2 arrives during this short section, its ISR clears the coils
     * as soon as interrupts are restored. CTIMER0 itself remains running. */
    const uint32_t primask = DisableGlobalIRQ();
    if (s_faultStopped)
    {
        EnableGlobalIRQ(primask);
        return;
    }

    const bool was_stepping = s_ticksUntilStep != 0U;
    if (was_stepping && --s_ticksUntilStep != 0U)
    {
        EnableGlobalIRQ(primask);
        return;
    }

    const uint32_t target = s_target;
    if (s_position == target)
    {
        if (was_stepping)
        {
            GPIO_PortClear(GPIO3, PHASE_MASK);
        }
        EnableGlobalIRQ(primask);
        return;
    }

    const bool forward = s_position < target;
    const uint32_t advance = forward ? 1U : HALF_STEP_COUNT - 1U;
    s_phase = (s_phase + advance) % HALF_STEP_COUNT;
    const uint32_t outputs = s_halfSteps[s_phase];
    GPIO_PortClear(GPIO3, PHASE_MASK & ~outputs);
    GPIO_PortSet(GPIO3, outputs);
    const uint32_t position = forward ? s_position + 1U : s_position - 1U;
    s_position = position;
    s_ticksUntilStep = position == target ? s_cruiseIntervalMs : ProfileInterval(position, target);
    EnableGlobalIRQ(primask);
}
