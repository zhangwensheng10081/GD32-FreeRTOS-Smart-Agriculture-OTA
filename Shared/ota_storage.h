#ifndef OTA_STORAGE_H
#define OTA_STORAGE_H
#include <stdint.h>
#define OTA_APP_BASE       0x08004000UL
#define OTA_APP_CAPACITY   0x0003C000UL
#define OTA_DOWNLOAD_BASE  0x000000UL
#define OTA_BACKUP_BASE    0x040000UL
#define OTA_MAGIC          0x4F544132UL
#define OTA_COMMIT         0xC0DECAFEUL
#define OTA_FORMAT         3UL
#define OTA_IDLE           0UL
#define OTA_READY          1UL
#define OTA_BACKING_UP     2UL
#define OTA_INSTALLING     3UL
#define OTA_TRIAL          4UL
#define OTA_ROLLING_BACK   5UL
typedef struct {
    uint32_t length, crc32;
    uint8_t version[8];
} OTA_Image;
typedef struct {
    uint32_t magic, format, sequence, state, attempts;
    OTA_Image candidate, active, backup;
    uint32_t last_error, record_crc, commit;
} OTA_Record;
typedef char OTA_Record_size_check[(sizeof(OTA_Record) == 80) ? 1 : -1];
int OTA_Load(OTA_Record *record);
int OTA_Save(OTA_Record *record);
int OTA_IsBlank(void);
uint32_t OTA_CRC32(uint32_t crc, const uint8_t *data, uint32_t length);
uint32_t OTA_InternalCRC(uint32_t length);
uint32_t OTA_ExternalCRC(uint32_t base, uint32_t length);
int OTA_VectorValid(const uint8_t *vectors, uint32_t length);
void OTA_WatchdogStart(void);
void OTA_WatchdogFeed(void);
#endif
