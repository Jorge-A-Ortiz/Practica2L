#include "manual_angle.h"
#include "stepper.h"

static bool s_entering;
static bool s_has_digit;
static uint32_t s_degrees;

static void ClearEntry(void)
{
    s_has_digit = false;
    s_degrees = 0U;
}

void ManualAngle_Cancel(void)
{
    ClearEntry();
    s_entering = false;
}

void ManualAngle_HandleKey(char key)
{
    if (key == 'A')
    {
        ClearEntry();
        s_entering = true;
        return;
    }
    if (!s_entering)
    {
        return;
    }
    if (key == '*')
    {
        ClearEntry();
    }
    else if (key == '#')
    {
        if (s_has_digit && s_degrees <= STEPPER_MAX_ANGLE_DEGREES)
        {
            (void)Stepper_Goto(s_degrees);
        }
        ManualAngle_Cancel();
    }
    else if (key >= '0' && key <= '9')
    {
        s_has_digit = true;
        /* Saturate invalid input, avoiding overflow and accidental wraparound. */
        if (s_degrees <= STEPPER_MAX_ANGLE_DEGREES)
        {
            s_degrees = s_degrees * 10U + (uint32_t)(key - '0');
            if (s_degrees > STEPPER_MAX_ANGLE_DEGREES)
            {
                s_degrees = STEPPER_MAX_ANGLE_DEGREES + 1U;
            }
        }
    }
}
