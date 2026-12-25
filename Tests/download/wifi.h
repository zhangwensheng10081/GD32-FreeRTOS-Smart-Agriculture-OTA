#ifndef TEST_WIFI_H
#define TEST_WIFI_H
#include <stdint.h>
typedef struct { int tid,ota_num,ota_counter,ota_last; } OTA_CB;
void WiFi_Reset(void);
void WiFi_CheckOTATask(void);
void u1_printf(char *,...);
void u2_TxDataBuf(uint8_t *,uint32_t);
#endif
