#ifndef __STMFLASH_H__
#define __STMFLASH_H__
#include <stdint.h>
uint8_t BoardFlash_Write(uint32_t address, uint32_t *buffer, uint32_t length);
uint8_t BoardFlash_Erase(uint16_t start, uint16_t count);
uint8_t Load_APP(uint32_t address);
#endif
