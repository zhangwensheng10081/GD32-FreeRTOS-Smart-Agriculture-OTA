#ifndef __WiFi_H
#define __WiFi_H

#include "usart.h"
#include "stdint.h"

typedef struct{
	int tid;
	int ota_num;
	int ota_counter;
	int ota_last;
}OTA_CB;

#define WIFI_RESET(x)    gpio_bit_write(GPIOA, GPIO_PIN_1, (bit_status)x)

void WiFi_Reset(void);
void WiFi_ProcessData(uint8_t *, uint16_t);
void Server_ProcessData(uint8_t *, uint16_t);
void WiFi_PropertyPost(char *);
void WiFi_EventPost(char *);
void WiFi_SyncState(void);
void WiFi_ActiveEvent(void);
void WiFi_PropertyVersion(void);
void WiFi_CheckOTATask(void);
void OTAServer_ProcessData(uint8_t *, uint16_t);
void WiFi_OTADownload(uint32_t, uint32_t);

#endif
