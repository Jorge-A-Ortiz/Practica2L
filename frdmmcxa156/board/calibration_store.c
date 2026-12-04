#include "calibration_store.h"
#include "fsl_romapi.h"
#include "stepper.h"

#include <stddef.h>
#include <string.h>

#define CAL_MAGIC 0x5343414CUL
#define CAL_VERSION 1U
#define CAL_CHECK_XOR 0xA53C91E7UL
#define CAL_SLOT_COUNT 2U

extern const uint8_t __calibration_flash_start__[];
extern const uint8_t __calibration_flash_end__[];

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t generation;
    uint32_t stepsPerRevolution;
    uint32_t checksum;
} calibration_record_t;

static flash_config_t s_flash;
static uint32_t s_sectorSize;
static unsigned s_activeSlot;
static calibration_record_t s_current;

static bool ValidSteps(uint32_t steps)
{
    return steps >= STEPPER_MIN_STEPS_PER_REVOLUTION && steps <= STEPPER_MAX_STEPS_PER_REVOLUTION;
}

static uint32_t Checksum(const calibration_record_t *record)
{
    return record->magic ^ record->version ^ record->generation ^ record->stepsPerRevolution ^ CAL_CHECK_XOR;
}

static uint32_t SlotAddress(unsigned slot)
{
    return (uint32_t)(uintptr_t)__calibration_flash_start__ + slot * s_sectorSize;
}

static bool ReadSlot(unsigned slot, calibration_record_t *record)
{
    const uint32_t address = SlotAddress(slot);
    if (FLASH_VerifyErasePage(&s_flash, address, FSL_FEATURE_FLASH_PFLASH_PAGE_SIZE) == kStatus_Success)
    {
        return false;
    }

    uint32_t page[FSL_FEATURE_FLASH_PFLASH_PAGE_SIZE / sizeof(uint32_t)];
    if (FLASH_Read(&s_flash, address, (uint8_t *)page, sizeof(page)) != kStatus_Success)
    {
        return false;
    }

    (void)memcpy(record, page, sizeof(*record));
    return record->magic == CAL_MAGIC && record->version == CAL_VERSION &&
           ValidSteps(record->stepsPerRevolution) && record->checksum == Checksum(record);
}

status_t CalibrationStore_Init(void)
{
    uint32_t sectorSize, pageSize, base, total;
    status_t status = FLASH_Init(&s_flash);
    if (status != kStatus_Success)
    {
        return status;
    }
    if (FLASH_GetProperty(&s_flash, kFLASH_PropertyPflashSectorSize, &sectorSize) != kStatus_Success ||
        FLASH_GetProperty(&s_flash, kFLASH_PropertyPflashPageSize, &pageSize) != kStatus_Success ||
        FLASH_GetProperty(&s_flash, kFLASH_PropertyPflashBlockBaseAddr, &base) != kStatus_Success ||
        FLASH_GetProperty(&s_flash, kFLASH_PropertyPflashTotalSize, &total) != kStatus_Success)
    {
        return kStatus_Fail;
    }

    const uint32_t start = (uint32_t)(uintptr_t)__calibration_flash_start__;
    const uint32_t end = (uint32_t)(uintptr_t)__calibration_flash_end__;
    if (sectorSize != FSL_FEATURE_FLASH_PFLASH_SECTOR_SIZE ||
        pageSize != FSL_FEATURE_FLASH_PFLASH_PAGE_SIZE ||
        start < base || end < start || end - base > total ||
        start % sectorSize != 0U || end - start < CAL_SLOT_COUNT * sectorSize)
    {
        return kStatus_Fail;
    }

    s_sectorSize = sectorSize;
    s_activeSlot = CAL_SLOT_COUNT;
    for (unsigned slot = 0U; slot < CAL_SLOT_COUNT; ++slot)
    {
        calibration_record_t record;
        if (ReadSlot(slot, &record) &&
            (s_activeSlot == CAL_SLOT_COUNT || (record.generation - s_current.generation) < 0x80000000U))
        {
            s_current = record;
            s_activeSlot = slot;
        }
    }
    return kStatus_Success;
}

bool CalibrationStore_LoadSteps(uint32_t *stepsPerRevolution)
{
    if (s_sectorSize == 0U || s_activeSlot == CAL_SLOT_COUNT || stepsPerRevolution == NULL)
    {
        return false;
    }

    *stepsPerRevolution = s_current.stepsPerRevolution;
    return true;
}

status_t CalibrationStore_SaveSteps(uint32_t stepsPerRevolution)
{
    if (s_sectorSize == 0U || !ValidSteps(stepsPerRevolution))
    {
        return kStatus_InvalidArgument;
    }
    const bool hasCurrent = s_activeSlot < CAL_SLOT_COUNT;
    if (hasCurrent && stepsPerRevolution == s_current.stepsPerRevolution)
    {
        return kStatus_Success;
    }

    /* Keep the current record intact until its replacement is verified. */
    const unsigned slot = hasCurrent ? 1U - s_activeSlot : 0U;
    const uint32_t address = SlotAddress(slot);
    calibration_record_t record = {
        .magic = CAL_MAGIC,
        .version = CAL_VERSION,
        .generation = hasCurrent ? s_current.generation + 1U : 1U,
        .stepsPerRevolution = stepsPerRevolution,
    };
    record.checksum = Checksum(&record);
    uint32_t page[FSL_FEATURE_FLASH_PFLASH_PAGE_SIZE / sizeof(uint32_t)];
    (void)memset(page, 0xFF, sizeof(page));
    (void)memcpy(page, &record, sizeof(record));

    const uint32_t irqState = DisableGlobalIRQ();
    status_t status = FLASH_EraseSector(&s_flash, address, s_sectorSize, kFLASH_ApiEraseKey);
    if (status == kStatus_Success)
    {
        status = FLASH_ProgramPage(&s_flash, address, (uint8_t *)page, sizeof(page));
    }
    if (status == kStatus_Success)
    {
        uint32_t failedAddress, failedData;
        status = FLASH_VerifyProgram(&s_flash, address, sizeof(page), (const uint8_t *)page,
                                     &failedAddress, &failedData);
    }
    EnableGlobalIRQ(irqState);

    if (status == kStatus_Success)
    {
        s_current = record;
        s_activeSlot = slot;
    }
    return status;
}
