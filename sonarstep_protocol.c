#include "sonarstep_protocol.h"
#include "stepper.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define DISTANCE_MIN_MM 20U
#define DISTANCE_MAX_MM 4000U

static const struct
{
    const char *text;
    sonarstep_command_kind_t kind;
} s_fixedCommands[] = {
    {"RESET", kSonarCommandReset},
    {"MODE MAN", kSonarCommandManual},
    {"MODE SCAN", kSonarCommandScan},
    {"MODE ALARM", kSonarCommandAlarm},
    {"MEAS", kSonarCommandMeasure},
    {"TEMP", kSonarCommandTemperature},
    {"STATUS", kSonarCommandStatus},
    {"STOP", kSonarCommandStop},
    {"CAL GET", kSonarCommandCalibrationGet},
};

static sonarstep_command_t NumericCommand(sonarstep_command_kind_t kind, const char *argument,
                                          long minimum, long maximum)
{
    char *end;
    const long value = strtol(argument, &end, 10);
    const bool hasNumber = end != argument;
    while (*end == ' ')
    {
        ++end;
    }
    const bool valid = hasNumber && *end == '\0' && value >= minimum && value <= maximum;
    return (sonarstep_command_t){.kind = kind, .valid = valid, .argument = valid ? (uint32_t)value : 0U};
}

sonarstep_command_t SonarStep_ParseCommand(const char *line)
{
    const sonarstep_command_t unknown = {.kind = kSonarCommandUnknown};
    if (line == NULL)
    {
        return unknown;
    }
    for (size_t i = 0U; i < sizeof(s_fixedCommands) / sizeof(s_fixedCommands[0]); ++i)
    {
        if (strcmp(line, s_fixedCommands[i].text) == 0)
        {
            return (sonarstep_command_t){.kind = s_fixedCommands[i].kind, .valid = true};
        }
    }

    const size_t gotoLength = sizeof("GOTO") - 1U;
    if (strncmp(line, "GOTO", gotoLength) == 0 && (line[gotoLength] == ' ' || line[gotoLength] == '\0'))
    {
        return NumericCommand(kSonarCommandGoto, line + gotoLength, 0, STEPPER_MAX_ANGLE_DEGREES);
    }
    const size_t saveLength = sizeof("CAL SAVE") - 1U;
    if (strncmp(line, "CAL SAVE", saveLength) == 0 && (line[saveLength] == ' ' || line[saveLength] == '\0'))
    {
        return NumericCommand(kSonarCommandCalibrationSave, line + saveLength,
                              STEPPER_MIN_STEPS_PER_REVOLUTION, STEPPER_MAX_STEPS_PER_REVOLUTION);
    }
    return unknown;
}

float SonarStep_SoundSpeedMps(float temperatureC)
{
    return 331.3f + 0.606f * temperatureC;
}

uint16_t SonarStep_DistanceMm(uint32_t echoUs, float temperatureC)
{
    const float distanceMm = ((float)echoUs * SonarStep_SoundSpeedMps(temperatureC)) / 2000.0f;
    if (distanceMm >= DISTANCE_MIN_MM && distanceMm <= DISTANCE_MAX_MM)
    {
        return (uint16_t)(distanceMm + 0.5f);
    }
    return 0U;
}
