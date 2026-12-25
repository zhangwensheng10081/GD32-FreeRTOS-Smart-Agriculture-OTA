#ifndef HOST_MAIN_H
#define HOST_MAIN_H
#include <stdint.h>
#define FLASH_BASE_ADDR 0x08000000UL
#define FLASH_SECTOR_SIZE 2048UL
#define FLASH_SECTO_NUM 128
#define FLASH_A_START_SECTOR 8
#define FLASH_A_SECTO_NUM 120
#define FLASH_A_ADDR 0x08004000UL
typedef struct { uint8_t Version[8]; } Info_CB;
extern Info_CB info;
#endif
