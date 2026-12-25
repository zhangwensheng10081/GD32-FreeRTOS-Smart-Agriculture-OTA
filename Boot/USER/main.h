#ifndef __MAIN_H
#define __MAIN_H

#include "stdint.h"

#define FLASH_BASE_ADDR        0x08000000UL
#define FLASH_SECTO_NUM        128
#define FLASH_SECTOR_SIZE      2048
#define FLASH_BOOT_SECTO_NUM   8
#define FLASH_A_SECTO_NUM      (FLASH_SECTO_NUM - FLASH_BOOT_SECTO_NUM)
#define FLASH_A_ADDR           (FLASH_BASE_ADDR + FLASH_BOOT_SECTO_NUM * FLASH_SECTOR_SIZE)
#define FLASH_A_START_SECTOR   ((FLASH_A_ADDR - FLASH_BASE_ADDR) / FLASH_SECTOR_SIZE)

#include "app_info.h"
#include "ota_storage.h"
#endif
