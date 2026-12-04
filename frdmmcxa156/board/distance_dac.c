#include "distance_dac.h"
#include "peripherals.h"
#include "fsl_dac.h"

#define DAC_CODE_MAX 4095U
#define DAC_REFERENCE_MV 3300U
#define DAC_MAX_OUTPUT_MV 3000U
#define SINE_SAMPLES 32U
static const uint16_t s_sine[SINE_SAMPLES] = {2048,2447,2831,3185,3495,3745,3932,4043,4079,4043,3932,3745,3495,3185,2831,2447,2048,1648,1264,910,600,350,163,52,16,52,163,350,600,910,1264,1648};
static volatile bool s_toneMode;
static uint16_t s_distanceCode;
static uint8_t s_phase;
static uint16_t s_sweepTicks;
static uint8_t s_phaseStep=1U;
static bool s_sweepUp=true;

void DistanceDac_Init(void){s_toneMode=false;s_phase=0U;s_sweepTicks=0U;s_distanceCode=0U;DAC_SetData(DAC0_PERIPHERAL,0U);}
uint16_t DistanceDac_SetSonarDistanceMm(uint16_t sonarDistanceMm){uint16_t mv=(sonarDistanceMm>3000U)?3000U:sonarDistanceMm;s_distanceCode=(uint16_t)(((uint32_t)mv*DAC_CODE_MAX+DAC_REFERENCE_MV/2U)/DAC_REFERENCE_MV);if(!s_toneMode)DAC_SetData(DAC0_PERIPHERAL,s_distanceCode);return mv;}
void DistanceDac_ToggleMode(void){s_toneMode=!s_toneMode;s_phase=0U;s_sweepTicks=0U;s_phaseStep=1U;s_sweepUp=true;if(!s_toneMode)DAC_SetData(DAC0_PERIPHERAL,s_distanceCode);}
bool DistanceDac_IsToneMode(void){return s_toneMode;}
void DistanceDac_Tick(void){if(!s_toneMode)return;DAC_SetData(DAC0_PERIPHERAL,s_sine[s_phase]);s_phase=(uint8_t)((s_phase+s_phaseStep)&(SINE_SAMPLES-1U));if(++s_sweepTicks>=2000U){s_sweepTicks=0U;if(s_sweepUp){if(s_phaseStep>=4U)s_sweepUp=false;else ++s_phaseStep;}else{if(s_phaseStep<=1U)s_sweepUp=true;else --s_phaseStep;}}}