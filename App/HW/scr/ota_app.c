/* 试运行确认和手动回滚 */
#include "gd32f30x.h"
#include "main.h"
#include "ota_app.h"
#include "ota_storage.h"
#include "eeprom.h"
#include "systick.h"
#include "w25qxx.h"
#include <string.h>

#define OTA_TRIAL_HEALTH_MS 10000UL
#define OTA_ERR_MANUAL      7UL

static OTA_Record record;
static uint8_t have_record;
static uint8_t trial;
static uint8_t trial_failed;
static uint32_t trial_started;

static int version_valid(const uint8_t *version)
{
    uint32_t i;
    if (!version[0]) return 0;
    for (i=0; i<sizeof(record.active.version); ++i) {
        uint8_t c=version[i];
        if (c==0) return i>0;
        if (!((c>='0' && c<='9') || (c>='A' && c<='Z') ||
              (c>='a' && c<='z') || c=='.' || c=='-' || c=='_')) return 0;
    }
    return 0;
}

static void sync_version(const uint8_t *version)
{
    uint8_t changed=0;
    uint32_t i;
    for (i=0; i<sizeof(info.Version); ++i) {
        uint8_t v=(i<sizeof(record.active.version)) ? version[i] : 0;
        if (info.Version[i]!=v) changed=1;
        info.Version[i]=v;
    }
    info.Version[sizeof(info.Version)-1]=0;
    if (changed) EEprom_WriteData(0, info.Version, sizeof(info.Version));
}

static int initialize_if_blank(void)
{
    OTA_Record initial;
    if (!OTA_IsBlank()) return 0;
    memset(&initial,0,sizeof(initial));
    initial.state=OTA_IDLE;
    initial.active.length=OTA_APP_CAPACITY;
    initial.active.crc32=OTA_InternalCRC(initial.active.length);
    if (version_valid(info.Version)) memcpy(initial.active.version,info.Version,
                                             sizeof(initial.active.version));
    else memcpy(initial.active.version,"1.0.0",6);
    if (!OTA_VectorValid((const uint8_t *)OTA_APP_BASE,initial.active.length) || !OTA_Save(&initial)) return 0;
    record=initial;
    have_record=1;
    return 1;
}

void OTA_AppInit(void)
{
    OTA_WatchdogFeed();
    have_record=(uint8_t)OTA_Load(&record);
    if (!have_record) have_record=(uint8_t)initialize_if_blank();
    trial=0;
    trial_failed=0;
    if (!have_record) return;

    if (record.state==OTA_TRIAL && record.attempts==1U &&
        record.candidate.length>=8U && record.candidate.length<=OTA_APP_CAPACITY) {
        sync_version(record.candidate.version);
        trial=1;
        trial_started=HAL_GetTick();
    } else if (record.state==OTA_IDLE) {
        if (!version_valid(record.active.version)) {
            memcpy(record.active.version,"1.0.0",6);
            record.active.version[6]=record.active.version[7]=0;
            if (!OTA_Save(&record)) { have_record=0; return; }
        }
        sync_version(record.active.version);
    }
    OTA_WatchdogFeed();
}

int OTA_AppIsTrial(void) { return trial!=0; }

static void confirm_trial(void)
{
    OTA_Record next=record;
    if (!OTA_VectorValid((const uint8_t *)OTA_APP_BASE,record.candidate.length) ||
        OTA_InternalCRC(record.candidate.length)!=record.candidate.crc32) {

        trial_failed=1;
        NVIC_SystemReset();
        return;
    }
    next.active=record.candidate;
    next.state=OTA_IDLE;
    next.attempts=0;
    next.last_error=0;
    if (!OTA_Save(&next)) {
        trial_failed=1;
        NVIC_SystemReset();
        return;
    }
    record=next;
    trial=0;
    sync_version(record.active.version);
    OTA_WatchdogFeed();
}

void OTA_AppPoll(void)
{
    if (trial_failed) return;
    if (trial && (uint32_t)(HAL_GetTick()-trial_started)>=OTA_TRIAL_HEALTH_MS)
        confirm_trial();
    else OTA_WatchdogFeed();
}

int OTA_AppRequestRollback(void)
{
    OTA_Record next;
    uint8_t vectors[8];
    uint32_t crc;
    if (!have_record || trial || record.state!=OTA_IDLE ||
        record.backup.length<8U || record.backup.length>OTA_APP_CAPACITY) return 0;
    if (!OTA_VectorValid((const uint8_t *)OTA_APP_BASE,record.active.length) ||
        OTA_InternalCRC(record.active.length)!=record.active.crc32) return 0;
    if (!W25Qxx_IsReady()) return 0;
    W25Qxx_Read(vectors,OTA_BACKUP_BASE,sizeof(vectors));
    if (!W25Qxx_IsReady() || !OTA_VectorValid(vectors,record.backup.length)) return 0;
    crc=OTA_ExternalCRC(OTA_BACKUP_BASE,record.backup.length);
    if (!W25Qxx_IsReady() || crc!=record.backup.crc32) return 0;
    next=record;
    next.candidate=record.active;
    next.state=OTA_ROLLING_BACK;
    next.attempts=0;
    next.last_error=OTA_ERR_MANUAL;
    if (!OTA_Save(&next)) return 0;
    record=next;
    NVIC_SystemReset();
    return 1;
}
