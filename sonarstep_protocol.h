#ifndef SONARSTEP_PROTOCOL_H
#define SONARSTEP_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    kSonarCommandUnknown,
    kSonarCommandReset,
    kSonarCommandManual,
    kSonarCommandScan,
    kSonarCommandAlarm,
    kSonarCommandMeasure,
    kSonarCommandTemperature,
    kSonarCommandStatus,
    kSonarCommandStop,
    kSonarCommandGoto,
    kSonarCommandCalibrationGet,
    kSonarCommandCalibrationSave,
} sonarstep_command_kind_t;

typedef struct
{
    sonarstep_command_kind_t kind;
    bool valid;
    uint32_t argument;
} sonarstep_command_t;

sonarstep_command_t SonarStep_ParseCommand(const char *line);
float SonarStep_SoundSpeedMps(float temperatureC);
/* Zero represents an echo outside the supported distance range. */
uint16_t SonarStep_DistanceMm(uint32_t echoUs, float temperatureC);

#endif
