#include "hcsr04.h"

#include "clock_config.h"
#include "fsl_ctimer.h"
#include "fsl_gpio.h"
#include "fsl_port.h"

enum
{
    TRIGGER_US = 12U,
    ECHO_TIMEOUT_US = 30000U,
    COUNTER_HZ = 1000000U,
};

typedef enum
{
    kIdle,
    kTriggerHigh,
    kWaitingRise,
    kWaitingFall,
    kEchoReady,
    kTimedOut,
} measurement_state_t;

static volatile measurement_state_t s_state;
static uint32_t s_rise_us;
static volatile uint32_t s_echo_us;

static void FinishMeasurement(measurement_state_t result)
{
    CTIMER_StopTimer(CTIMER1);
    CTIMER_EnableRisingEdgeCapture(CTIMER1, kCTIMER_Capture_0, false);
    CTIMER_EnableFallingEdgeCapture(CTIMER1, kCTIMER_Capture_1, false);
    GPIO_PinWrite(GPIO3, 17U, 0U);
    s_state = result;
}

static void HandleTimer(uint32_t flags)
{
    if ((flags & kCTIMER_Match1Flag) != 0U)
    {
        FinishMeasurement(kTimedOut);
        return;
    }

    if ((flags & kCTIMER_Match0Flag) != 0U && s_state == kTriggerHigh)
    {
        s_state = kWaitingRise;
        CTIMER_SetupCapture(CTIMER1, kCTIMER_Capture_0, kCTIMER_Capture_RiseEdge, true);
        CTIMER_SetupCapture(CTIMER1, kCTIMER_Capture_1, kCTIMER_Capture_FallEdge, true);
        GPIO_PinWrite(GPIO3, 17U, 0U);
    }

    if ((flags & kCTIMER_Capture0Flag) != 0U && s_state == kWaitingRise)
    {
        s_rise_us = CTIMER_GetCaptureValue(CTIMER1, kCTIMER_Capture_0);
        CTIMER_EnableRisingEdgeCapture(CTIMER1, kCTIMER_Capture_0, false);
        s_state = kWaitingFall;
    }

    if ((flags & kCTIMER_Capture1Flag) != 0U && s_state == kWaitingFall)
    {
        const uint32_t fall_us = CTIMER_GetCaptureValue(CTIMER1, kCTIMER_Capture_1);
        if (fall_us > s_rise_us)
        {
            s_echo_us = fall_us - s_rise_us;
            FinishMeasurement(kEchoReady);
        }
    }
}

void Hcsr04_Init(void)
{
    CLOCK_EnableClock(kCLOCK_GatePORT3);
    CLOCK_EnableClock(kCLOCK_GateGPIO3);
    PORT_SetPinMux(PORT3, 17U, kPORT_MuxAlt0);
    const gpio_pin_config_t trig_config = {.pinDirection = kGPIO_DigitalOutput, .outputLogic = 0U};
    GPIO_PinInit(GPIO3, 17U, &trig_config);
    static ctimer_callback_t callback[] = {HandleTimer};
    ctimer_config_t config;
    ctimer_match_config_t match = {
        .matchValue = TRIGGER_US,
        .enableInterrupt = true,
    };

    CLOCK_AttachClk(kFRO12M_to_CTIMER1);
    CLOCK_SetClockDiv(kCLOCK_DivCTIMER1, 1U);
    CTIMER_GetDefaultConfig(&config);
    config.prescale = BOARD_BOOTCLOCKFRO12M_FRO_12M_CLOCK / COUNTER_HZ - 1U;
    CTIMER_Init(CTIMER1, &config);
    CTIMER_RegisterCallBack(CTIMER1, callback, kCTIMER_SingleCallback);
    CTIMER_SetupMatch(CTIMER1, kCTIMER_Match_0, &match);
    match.matchValue = ECHO_TIMEOUT_US;
    CTIMER_SetupMatch(CTIMER1, kCTIMER_Match_1, &match);
    NVIC_SetPriority(CTIMER1_IRQn, 2U);
    EnableIRQ(CTIMER1_IRQn);
}

bool Hcsr04_Start(void)
{
    if (s_state != kIdle)
    {
        return false;
    }

    CTIMER_Reset(CTIMER1);
    CTIMER_ClearStatusFlags(CTIMER1, kCTIMER_Match0Flag | kCTIMER_Match1Flag |
                                    kCTIMER_Capture0Flag | kCTIMER_Capture1Flag);
    s_state = kTriggerHigh;
    GPIO_PinWrite(GPIO3, 17U, 1U);
    CTIMER_StartTimer(CTIMER1);
    return true;
}

hcsr04_result_t Hcsr04_TakeResult(uint32_t *echo_us)
{
    const measurement_state_t state = s_state;
    if (state == kEchoReady)
    {
        *echo_us = s_echo_us;
        s_state = kIdle;
        return kHcsr04_Echo;
    }
    if (state == kTimedOut)
    {
        s_state = kIdle;
        return kHcsr04_NoEcho;
    }
    return kHcsr04_Pending;
}



