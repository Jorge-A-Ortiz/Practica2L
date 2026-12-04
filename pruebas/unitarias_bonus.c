#include "sonarstep_protocol.h"

#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>

static void TestCommands(void)
{
    static const struct
    {
        const char *line;
        sonarstep_command_kind_t kind;
        bool valid;
        uint32_t argument;
    } cases[] = {
        {"MODE MAN", kSonarCommandManual, true, 0},
        {"MODE SCAN", kSonarCommandScan, true, 0},
        {"MODE ALARM", kSonarCommandAlarm, true, 0},
        {"MEAS", kSonarCommandMeasure, true, 0},
        {"TEMP", kSonarCommandTemperature, true, 0},
        {"STATUS", kSonarCommandStatus, true, 0},
        {"STOP", kSonarCommandStop, true, 0},
        {"RESET", kSonarCommandReset, true, 0},
        {"CAL GET", kSonarCommandCalibrationGet, true, 0},
        {"GOTO 0", kSonarCommandGoto, true, 0},
        {"GOTO 90", kSonarCommandGoto, true, 90},
        {"GOTO 180", kSonarCommandGoto, true, 180},
        {"GOTO  +135  ", kSonarCommandGoto, true, 135},
        {"GOTO", kSonarCommandGoto, false, 0},
        {"GOTO -1", kSonarCommandGoto, false, 0},
        {"GOTO 181", kSonarCommandGoto, false, 0},
        {"GOTO 90.5", kSonarCommandGoto, false, 0},
        {"GOTO 90 5", kSonarCommandGoto, false, 0},
        {"GOTO 9999999999999999999999999", kSonarCommandGoto, false, 0},
        {"CAL SAVE 512", kSonarCommandCalibrationSave, true, 512},
        {"CAL SAVE 4096", kSonarCommandCalibrationSave, true, 4096},
        {"CAL SAVE 16384", kSonarCommandCalibrationSave, true, 16384},
        {"CAL SAVE 511", kSonarCommandCalibrationSave, false, 0},
        {"CAL SAVE 16385", kSonarCommandCalibrationSave, false, 0},
        {"CAL SAVE", kSonarCommandCalibrationSave, false, 0},
        {"CAL SAVE x", kSonarCommandCalibrationSave, false, 0},
        {"GOTO90", kSonarCommandUnknown, false, 0},
        {"CAL SAVES 4096", kSonarCommandUnknown, false, 0},
        {"MODE AUTO", kSonarCommandUnknown, false, 0},
        {"STATUS ON", kSonarCommandUnknown, false, 0},
        {"", kSonarCommandUnknown, false, 0},
        {NULL, kSonarCommandUnknown, false, 0},
    };
    for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        const sonarstep_command_t result = SonarStep_ParseCommand(cases[i].line);
        assert(result.kind == cases[i].kind);
        assert(result.valid == cases[i].valid);
        assert(result.argument == cases[i].argument);
    }
    printf("Comandos: %zu casos correctos.\n", sizeof(cases) / sizeof(cases[0]));
}

static void TestDistance(void)
{
    static const struct
    {
        uint32_t echoUs;
        float temperatureC;
        uint16_t distanceMm;
    } cases[] = {
        {0U, 20.0f, 0U},
        {116U, 20.0f, 0U},
        {117U, 20.0f, 20U},
        {1000U, 20.0f, 172U},
        {10000U, -20.0f, 1596U},
        {10000U, 0.0f, 1657U},
        {10000U, 20.0f, 1717U},
        {10000U, 25.0f, 1732U},
        {10000U, 30.0f, 1747U},
        {23295U, 20.0f, 4000U},
        {23296U, 20.0f, 0U},
        {30000U, 20.0f, 0U},
        {UINT32_MAX, 20.0f, 0U},
        {10000U, NAN, 0U},
        {10000U, INFINITY, 0U},
    };
    for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        assert(SonarStep_DistanceMm(cases[i].echoUs, cases[i].temperatureC) == cases[i].distanceMm);
    }
    assert(fabsf(SonarStep_SoundSpeedMps(0.0f) - 331.30f) < 0.005f);
    assert(fabsf(SonarStep_SoundSpeedMps(20.0f) - 343.42f) < 0.005f);
    printf("Distancia: %zu casos correctos. Velocidad del sonido: 2 casos correctos.\n",
           sizeof(cases) / sizeof(cases[0]));
}

int main(void)
{
    TestCommands();
    TestDistance();
    return 0;
}
