#include "hcsr04.h"

#include "clock_config.h"
#include "fsl_ctimer.h"
#include "fsl_gpio.h"
#include "fsl_inputmux.h"
#include "fsl_port.h"
#include "fsl_reset.h"

enum
{
    HCSR04_TRIG_PIN = 17U,
    HCSR04_ECHO_PIN = 6U,
    HCSR04_TRIGGER_US = 12U,
    HCSR04_TIMEOUT_US = 30000U,
    HCSR04_COUNTER_HZ = 1000000U,
};

typedef enum
{
    kMeasureIdle,
    kMeasureTrigger,
    kMeasureWaitingRise,
    kMeasureWaitingFall,
    kMeasureEchoReady,
    kMeasureTimeout,
} measurement_state_t;

static volatile measurement_state_t s_state;
static volatile uint32_t s_echoWidthUs;
static uint32_t s_riseTimeUs;

static void FinishMeasurement(measurement_state_t result)
{
    CTIMER_StopTimer(CTIMER1);
    CTIMER_EnableRisingEdgeCapture(CTIMER1, kCTIMER_Capture_0, false);
    CTIMER_EnableFallingEdgeCapture(CTIMER1, kCTIMER_Capture_0, false);
    GPIO_PinWrite(GPIO3, HCSR04_TRIG_PIN, 0U);
    s_state = result;
}

static void Hcsr04_TimerCallback(uint32_t flags)
{
    if ((flags & kCTIMER_Match1Flag) != 0U)
    {
        FinishMeasurement(kMeasureTimeout);
        return;
    }

    if (((flags & kCTIMER_Match0Flag) != 0U) && (s_state == kMeasureTrigger))
    {
        GPIO_PinWrite(GPIO3, HCSR04_TRIG_PIN, 0U);
        s_state = kMeasureWaitingRise;
        CTIMER_SetupCapture(CTIMER1, kCTIMER_Capture_0, kCTIMER_Capture_RiseEdge, true);
        return;
    }

    if (((flags & kCTIMER_Capture0Flag) != 0U) && (s_state == kMeasureWaitingRise))
    {
        s_riseTimeUs = CTIMER_GetCaptureValue(CTIMER1, kCTIMER_Capture_0);
        s_state = kMeasureWaitingFall;
        CTIMER_SetupCapture(CTIMER1, kCTIMER_Capture_0, kCTIMER_Capture_FallEdge, true);
        return;
    }

    if (((flags & kCTIMER_Capture0Flag) != 0U) && (s_state == kMeasureWaitingFall))
    {
        const uint32_t fallTimeUs = CTIMER_GetCaptureValue(CTIMER1, kCTIMER_Capture_0);
        s_echoWidthUs = fallTimeUs - s_riseTimeUs;
        FinishMeasurement(kMeasureEchoReady);
    }
}

void Hcsr04_Init(void)
{
    CLOCK_EnableClock(kCLOCK_GatePORT1);
    CLOCK_EnableClock(kCLOCK_GatePORT3);
    CLOCK_EnableClock(kCLOCK_GateGPIO3);
    CLOCK_EnableClock(kCLOCK_GateINPUTMUX0);
    RESET_ReleasePeripheralReset(kPORT1_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kPORT3_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kGPIO3_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kINPUTMUX0_RST_SHIFT_RSTn);

    PORT_SetPinMux(PORT3, HCSR04_TRIG_PIN, kPORT_MuxAlt0);
    const gpio_pin_config_t trigConfig = {
        .pinDirection = kGPIO_DigitalOutput,
        .outputLogic = 0U,
    };
    GPIO_PinInit(GPIO3, HCSR04_TRIG_PIN, &trigConfig);

    /* P1_6/CT_INP6 routes to CTIMER1 capture input 0 through INPUTMUX. */
    PORT_SetPinMux(PORT1, HCSR04_ECHO_PIN, kPORT_MuxAlt4);
    PORT_SetPinConfig(PORT1, HCSR04_ECHO_PIN,
                      &(const port_pin_config_t){.mux = kPORT_MuxAlt4, .inputBuffer = kPORT_InputBufferEnable});
    INPUTMUX_AttachSignal(INPUTMUX0, 0U, kINPUTMUX_CtimerInp6ToTimer1Captsel);

    CLOCK_AttachClk(kFRO12M_to_CTIMER1);
    CLOCK_SetClockDiv(kCLOCK_DivCTIMER1, 1U);

    ctimer_config_t timerConfig;
    CTIMER_GetDefaultConfig(&timerConfig);
    timerConfig.prescale = BOARD_BOOTCLOCKFRO12M_FRO_12M_CLOCK / HCSR04_COUNTER_HZ - 1U;
    CTIMER_Init(CTIMER1, &timerConfig);

    static ctimer_callback_t callback[] = {Hcsr04_TimerCallback};
    CTIMER_RegisterCallBack(CTIMER1, callback, kCTIMER_SingleCallback);

    ctimer_match_config_t matchConfig = {
        .matchValue = HCSR04_TRIGGER_US,
        .enableInterrupt = true,
    };
    CTIMER_SetupMatch(CTIMER1, kCTIMER_Match_0, &matchConfig);
    matchConfig.matchValue = HCSR04_TIMEOUT_US;
    CTIMER_SetupMatch(CTIMER1, kCTIMER_Match_1, &matchConfig);

    NVIC_SetPriority(CTIMER1_IRQn, 2U);
    EnableIRQ(CTIMER1_IRQn);
    s_state = kMeasureIdle;
}

bool Hcsr04_Start(void)
{
    if (s_state != kMeasureIdle)
    {
        return false;
    }

    CTIMER_Reset(CTIMER1);
    CTIMER_ClearStatusFlags(CTIMER1,
                            kCTIMER_Match0Flag | kCTIMER_Match1Flag | kCTIMER_Capture0Flag);
    s_state = kMeasureTrigger;
    GPIO_PinWrite(GPIO3, HCSR04_TRIG_PIN, 1U);
    CTIMER_StartTimer(CTIMER1);
    return true;
}

hcsr04_result_t Hcsr04_TakeResult(uint32_t *echo_us)
{
    if (echo_us == NULL)
    {
        return kHcsr04_Pending;
    }

    if (s_state == kMeasureEchoReady)
    {
        *echo_us = s_echoWidthUs;
        s_state = kMeasureIdle;
        return kHcsr04_Echo;
    }

    if (s_state == kMeasureTimeout)
    {
        s_state = kMeasureIdle;
        return kHcsr04_NoEcho;
    }

    return kHcsr04_Pending;
}

