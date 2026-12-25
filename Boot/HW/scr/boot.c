/* 固件安装、试运行和回滚 */
#include "gd32f30x.h"
#include "main.h"
#include "boot.h"
#include "stmflash.h"
#include "w25qxx.h"
#include "spi.h"
#include "usart.h"
#include "ota_storage.h"
#include <string.h>

#define BOOT_PAGE_BYTES 256U
#define BOOT_APP_BYTES ((uint32_t)FLASH_A_SECTO_NUM * FLASH_SECTOR_SIZE)
typedef char LayoutCheck[(FLASH_A_ADDR==OTA_APP_BASE && BOOT_APP_BYTES==OTA_APP_CAPACITY)?1:-1];
#define BOOT_ERR_CANDIDATE 2U
#define BOOT_ERR_ACTIVE 3U
#define BOOT_ERR_INSTALL 5U
#define BOOT_ERR_TRIAL 6U

static void Boot_Stop(const char *message)
{
    u1_Txdata((char *)message, (uint16_t)strlen(message));

    for (;;) { }
}

static int Boot_LengthValid(uint32_t length)
{
    return length >= 8U && length <= BOOT_APP_BYTES;
}

static int Boot_ExternalValid(uint32_t base, const OTA_Image *image)
{
    uint32_t vector[2], crc;
    if (!Boot_LengthValid(image->length) || !W25Qxx_IsReady()) return 0;
    W25Qxx_Read((uint8_t *)vector, base, sizeof(vector));
    if (!W25Qxx_IsReady() || !OTA_VectorValid((const uint8_t *)vector, image->length)) return 0;
    crc = OTA_ExternalCRC(base, image->length);
    return W25Qxx_IsReady() && crc == image->crc32;
}

static int Boot_InternalValid(const OTA_Image *image)
{
    return Boot_LengthValid(image->length)
        && OTA_VectorValid((const uint8_t *)FLASH_A_ADDR, image->length)
        && OTA_InternalCRC(image->length) == image->crc32;
}

static void Boot_Save(OTA_Record *record)
{
    if (!OTA_Save(record)) Boot_Stop("OTA journal write failed\r\n");
    OTA_WatchdogFeed();
}

static int Boot_Backup(const OTA_Image *active)
{
    uint32_t buffer[BOOT_PAGE_BYTES / 4U];
    uint32_t offset, amount;
    if (!Boot_InternalValid(active) || !W25Qxx_IsReady()) return 0;
    OTA_WatchdogFeed();
    for(offset=0;offset<active->length;offset+=65536UL) {
        W25Qxx_Erase_Block((uint8_t)((OTA_BACKUP_BASE+offset)>>16));
        if(!W25Qxx_IsReady()) return 0;
        OTA_WatchdogFeed();
    }
    if (!W25Qxx_IsReady()) return 0;
    for (offset = 0; offset < active->length; offset += BOOT_PAGE_BYTES) {
        amount = active->length - offset;
        if (amount > BOOT_PAGE_BYTES) amount = BOOT_PAGE_BYTES;
        memset(buffer, 0xFF, sizeof(buffer));
        memcpy(buffer, (const void *)(uintptr_t)(FLASH_A_ADDR + offset), amount);
        W25Qxx_Write_Data((uint8_t *)buffer, OTA_BACKUP_BASE + offset, BOOT_PAGE_BYTES);
        if (!W25Qxx_IsReady()) return 0;
        OTA_WatchdogFeed();
    }
    return Boot_ExternalValid(OTA_BACKUP_BASE, active);
}

static int Boot_CopyToInternal(uint32_t base, const OTA_Image *image)
{
    uint32_t buffer[BOOT_PAGE_BYTES / 4U];
    uint32_t offset, amount, aligned;

    if (!Boot_ExternalValid(base, image)) return 0;
    OTA_WatchdogFeed();
    if (BoardFlash_Erase(FLASH_A_START_SECTOR, FLASH_A_SECTO_NUM)) return 0;
    for (offset = 0; offset < image->length; offset += BOOT_PAGE_BYTES) {
        amount = image->length - offset;
        if (amount > BOOT_PAGE_BYTES) amount = BOOT_PAGE_BYTES;
        memset(buffer, 0xFF, sizeof(buffer));
        W25Qxx_Read((uint8_t *)buffer, base + offset, amount);
        if (!W25Qxx_IsReady()) return 0;
        aligned = (amount + 3U) & ~3U;
        if (BoardFlash_Write(FLASH_A_ADDR + offset, buffer, aligned)) return 0;
        OTA_WatchdogFeed();
    }
    return Boot_InternalValid(image);
}

static void Boot_RequestRollback(OTA_Record *record, uint32_t error)
{
    record->state = OTA_ROLLING_BACK;
    record->last_error = error;
    Boot_Save(record);
}

void BootLoader_Branch(void)
{
    OTA_Record record;
    if (!OTA_Load(&record)) {

        if (!OTA_IsBlank() || !OTA_VectorValid((const uint8_t *)FLASH_A_ADDR, BOOT_APP_BYTES))
            Boot_Stop("OTA metadata invalid; recovery required\r\n");
        memset(&record, 0, sizeof(record));
        record.state = OTA_IDLE;
        record.active.length = BOOT_APP_BYTES;
        record.active.crc32 = OTA_InternalCRC(BOOT_APP_BYTES);
        memcpy(record.active.version, info.Version, sizeof(record.active.version));
        Boot_Save(&record);
    }

    for (;;) {
        OTA_WatchdogFeed();
        switch (record.state) {
        case OTA_IDLE:
            if (!Boot_InternalValid(&record.active)) {
                if (!Boot_ExternalValid(OTA_BACKUP_BASE, &record.backup))
                    Boot_Stop("No valid application or backup\r\n");
                Boot_RequestRollback(&record, BOOT_ERR_ACTIVE);
                break;
            }
            OTA_WatchdogFeed();
            if (Load_APP(FLASH_A_ADDR)) Boot_Stop("Application vector invalid\r\n");
            Boot_Stop("Application returned\r\n");
            break;

        case OTA_READY:
            if (!Boot_ExternalValid(OTA_DOWNLOAD_BASE, &record.candidate)) {
                record.state = OTA_IDLE;
                record.last_error = BOOT_ERR_CANDIDATE;

                Boot_Save(&record);
                break;
            }
            if (!Boot_InternalValid(&record.active)) {
                Boot_RequestRollback(&record, BOOT_ERR_ACTIVE);
                break;
            }

            record.state = OTA_BACKING_UP;
            Boot_Save(&record);
            break;

        case OTA_BACKING_UP:

            if (!Boot_ExternalValid(OTA_DOWNLOAD_BASE, &record.candidate)) {
                record.state = OTA_IDLE;
                record.last_error = BOOT_ERR_CANDIDATE;

                memset(&record.backup, 0, sizeof(record.backup));
                Boot_Save(&record);
                break;
            }
            if (!Boot_Backup(&record.active)) Boot_Stop("Application backup failed\r\n");
            record.backup = record.active;
            record.state = OTA_INSTALLING;
            record.attempts = 0;
            record.last_error = 0;

            Boot_Save(&record);
            break;

        case OTA_INSTALLING:

            if (!Boot_ExternalValid(OTA_BACKUP_BASE, &record.backup))
                Boot_Stop("Rollback image invalid; installation stopped\r\n");
            if (!Boot_CopyToInternal(OTA_DOWNLOAD_BASE, &record.candidate)) {
                Boot_RequestRollback(&record, BOOT_ERR_INSTALL);
                break;
            }
            record.state = OTA_TRIAL;
            record.attempts = 0;
            Boot_Save(&record);
            break;

        case OTA_TRIAL:
            if (record.attempts != 0U || !Boot_InternalValid(&record.candidate)) {
                Boot_RequestRollback(&record, BOOT_ERR_TRIAL);
                break;
            }

            record.attempts = 1;
            Boot_Save(&record);
            OTA_WatchdogFeed();
            Load_APP(FLASH_A_ADDR);
            Boot_RequestRollback(&record, BOOT_ERR_TRIAL);
            break;

        case OTA_ROLLING_BACK:

            if (!Boot_CopyToInternal(OTA_BACKUP_BASE, &record.backup))
                Boot_Stop("Rollback restore failed\r\n");
            record.active = record.backup;

            record.state = OTA_IDLE;
            record.attempts = 0;
            Boot_Save(&record);
            break;

        default:
            Boot_Stop("Unknown OTA state; recovery required\r\n");
            break;
        }
    }
}

void BootLoader_Clear(void)
{
    usart_deinit(USART0);
    spi_i2s_deinit(SPI1);
}
