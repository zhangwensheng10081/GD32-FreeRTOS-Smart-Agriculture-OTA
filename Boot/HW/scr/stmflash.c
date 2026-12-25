/* 片内 Flash 擦写与应用跳转 */
#include "gd32f30x.h"
#include "main.h"
#include "stmflash.h"
#include "boot.h"
#include "ota_storage.h"

#define FLASH_END_ADDR (FLASH_BASE_ADDR + FLASH_SECTO_NUM * FLASH_SECTOR_SIZE)

uint8_t BoardFlash_Write(uint32_t address, uint32_t *buffer, uint32_t length)
{
    uint32_t word;
    if (!buffer || !length || (address & 3U) || (length & 3U)
        || length > FLASH_END_ADDR - FLASH_A_ADDR || address < FLASH_A_ADDR
        || address > FLASH_END_ADDR - length) return 1;
    fmc_unlock();
    while (length) {
        OTA_WatchdogFeed();
        word = *buffer++;
        if (fmc_word_program(address, word) != FMC_READY
            || *(volatile uint32_t *)address != word) {
            fmc_lock();
            return 1;
        }
        address += 4U;
        length -= 4U;
    }
    fmc_lock();
    return 0;
}

uint8_t BoardFlash_Erase(uint16_t start, uint16_t count)
{
    uint16_t sector;
    if (!count || start < FLASH_A_START_SECTOR || start >= FLASH_SECTO_NUM
        || count > FLASH_SECTO_NUM - start) return 1;
    fmc_unlock();
    for (sector = start; sector < start + count; ++sector) {
        OTA_WatchdogFeed();
        if (fmc_page_erase(FLASH_BASE_ADDR + sector * FLASH_SECTOR_SIZE) != FMC_READY) {
            fmc_lock();
            return 1;
        }
    }
    fmc_lock();
    return 0;
}

__asm void Boot_Jump(uint32_t stack, uint32_t entry)
{
    MSR MSP, r0
    MOVS r2, #0
    MSR BASEPRI, r2
    MSR FAULTMASK, r2
    MSR CONTROL, r2
    ISB
    CPSIE i
    BX r1
}

uint8_t Load_APP(uint32_t address)
{
    uint32_t stack, entry, bank;
    if (address != FLASH_A_ADDR
        || !OTA_VectorValid((const uint8_t *)address,
            (uint32_t)FLASH_A_SECTO_NUM * FLASH_SECTOR_SIZE)) return 1;
    stack = *(volatile uint32_t *)address;
    entry = *(volatile uint32_t *)(address + 4U);
    __disable_irq();
    BootLoader_Clear();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;
    for (bank = 0; bank < 2U; ++bank) {
        NVIC->ICER[bank] = 0xFFFFFFFFUL;
        NVIC->ICPR[bank] = 0xFFFFFFFFUL;
    }
    SCB->ICSR = SCB_ICSR_PENDSVCLR_Msk | SCB_ICSR_PENDSTCLR_Msk;
    SCB->VTOR = address;
    __DSB();
    __ISB();
    Boot_Jump(stack, entry);
    return 1;
}
