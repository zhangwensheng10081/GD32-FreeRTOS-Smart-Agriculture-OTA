#ifndef APP_INFO_H
#define APP_INFO_H
#include <stdint.h>
#define ADMIN_DATA 0x6AA65CC5UL
#define BOOT_OTA 0x5AA5C33CUL

typedef struct {
    uint8_t Version[8];
    uint32_t finger_admin;
    int finger_password;
    uint32_t finger_IDcounter;
    uint32_t OTA_flag;
    uint32_t OTA_firelen;
    uint32_t Body_Switch;
    uint32_t Curtain_Switch;
    uint32_t Pump_Switch;
    uint32_t ElecLock_Switch;
    uint32_t GreenHouse_Switch;
    uint32_t Colour_Power;
    uint32_t Colour_Data;
    uint32_t Colour_Bright;
    double Temp_Data;
    double Humi_Data;
    double Light_Data;
    uint32_t Soil_HighThreshold;
    uint32_t Soil_LowThreshold;
    uint32_t Finger_ID;
} Info_CB;
#define INFO_STRUCT_LEN sizeof(Info_CB)
extern Info_CB info;
#endif
