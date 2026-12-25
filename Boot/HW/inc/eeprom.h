#ifndef __EEPROM_H
#define __EEPROM_H

#include "stdint.h"

#define WADDR   0xA0
#define RADDR   0xA1

void EEprom_WriteOneByte(uint16_t ,uint8_t );
void EEprom_ReadSequential(uint16_t,uint8_t *,uint16_t);
void EEprom_ReadData(uint16_t ,void *, uint16_t);
void EEprom_WriteData(uint16_t, void *, uint16_t);
void EEprom_ReadInfo(void);

#endif
