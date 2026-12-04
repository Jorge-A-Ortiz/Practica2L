#include "calibration_store.h"
#include "mflash_file.h"

#include <string.h>

#define CAL_FILE_PATH "/stepper.cal"
#define CAL_MAGIC 0x5343414CUL
#define CAL_VERSION 1UL
#define CAL_CHECK_XOR 0xA53C91E7UL

#define STEPS_PER_REV_MIN 512U
#define STEPS_PER_REV_MAX 16384U

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t stepsPerRevolution;
    uint32_t checksum;
} calibration_record_t;

static const mflash_file_t s_files[] = {{CAL_FILE_PATH, sizeof(calibration_record_t)}};

static uint32_t Calibration_Checksum(const calibration_record_t *record)
{
    return record->magic ^ record->version ^ record->stepsPerRevolution ^ CAL_CHECK_XOR;
}

status_t CalibrationStore_Init(void)
{
    return mflash_init(s_files, true);
}

bool CalibrationStore_LoadSteps(uint32_t *stepsPerRevolution)
{
    if (stepsPerRevolution == NULL)
    {
        return false;
    }

    const uint8_t *data = NULL;
    uint32_t size = 0U;
    if (mflash_file_mmap(CAL_FILE_PATH, &data, &size) != kStatus_Success ||
        data == NULL || size < sizeof(calibration_record_t))
    {
        return false;
    }

    calibration_record_t record;
    (void)memcpy(&record, data, sizeof(record));
    if (record.magic != CAL_MAGIC || record.version != CAL_VERSION ||
        record.stepsPerRevolution < STEPS_PER_REV_MIN ||
        record.stepsPerRevolution > STEPS_PER_REV_MAX ||
        record.checksum != Calibration_Checksum(&record))
    {
        return false;
    }

    *stepsPerRevolution = record.stepsPerRevolution;
    return true;
}

status_t CalibrationStore_SaveSteps(uint32_t stepsPerRevolution)
{
    if (stepsPerRevolution < STEPS_PER_REV_MIN || stepsPerRevolution > STEPS_PER_REV_MAX)
    {
        return kStatus_InvalidArgument;
    }

    const calibration_record_t record = {
        .magic = CAL_MAGIC,
        .version = CAL_VERSION,
        .stepsPerRevolution = stepsPerRevolution,
        .checksum = 0U,
    };
    calibration_record_t stored = record;
    stored.checksum = Calibration_Checksum(&stored);
    return mflash_file_save(CAL_FILE_PATH, (const uint8_t *)&stored, sizeof(stored));
}