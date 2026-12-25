#ifndef __MAIN_H
#define __MAIN_H

#include "stdint.h"
#include "onenet_local.h"

#define MQTT_SERVER        "218.201.45.2"
#define MQTT_PORT          1883
#define OTA_SERVER         "iot-api.heclouds.com"
#define OTA_PORT           80

#define FINGER_ADMIN_EXIST 0x00000001UL
#define FINGER_TOUCH      0x00000002UL
#define FINGER_ADD_ADMIN  0x00000004UL
#define FINGER_ADD_PRINT  0x00000008UL
#define FINGER_VERIFY_PASSWORD 0x00000010UL
#define FINGER_CLEAR_PRINT 0x00000020UL
#define FINGER_ALL_EVENT  0x0000003FUL
#define SWITCH_OLED_PAGE  0x00000040UL
#define CONNECT_MQTT      0x10000000UL
#define CONNECT_OTA       0x20000000UL
#define CONNECT_WIFI      0x40000000UL
#define CONNECT_PING      0x80000000UL
#define WIFI_AIRKISS      0x01000000UL
#define OTA_EVENT         0x02000000UL
#define MQTT_SUB          0x04000000UL

#include "app_info.h"
#include "ota_storage.h"
extern uint32_t Event_Flag;
extern uint32_t Temp_EventFlag;
extern uint32_t Message_ID;
#endif
