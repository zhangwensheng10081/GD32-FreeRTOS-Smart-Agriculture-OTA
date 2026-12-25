#ifndef OTA_APP_H
#define OTA_APP_H

#include <stdint.h>

void OTA_AppInit(void);

int OTA_AppIsTrial(void);

void OTA_AppPoll(void);

int OTA_AppRequestRollback(void);

#endif
