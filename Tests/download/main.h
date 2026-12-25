#ifndef TEST_MAIN_H
#define TEST_MAIN_H
#include <stdint.h>
#define CONNECT_OTA 1UL
#define CONNECT_WIFI 2UL
#define CONNECT_MQTT 4UL
#define CONNECT_PING 8UL
#define MQTT_SUB 16UL
#define OTA_EVENT 32UL
#define PRODUCTID "product"
#define DEVICENAME "device"
extern uint32_t Event_Flag;
#endif
