#ifndef OTA_DOWNLOAD_H
#define OTA_DOWNLOAD_H
#include <stdint.h>
#include "ota_storage.h"
#define OTA_HTTP_CONNECT 0U
#define OTA_HTTP_VERSION 1U
#define OTA_HTTP_CHECK   2U
#define OTA_HTTP_IMAGE   3U
extern OTA_Record ota_record;
void OTA_HTTPRequestBegin(unsigned char phase);
void OTAServer_ProcessData(uint8_t *data, uint16_t length);
void WiFi_OTADownload(uint32_t start, uint32_t end);
void OTA_DownloadPoll(void);
#endif
