#ifndef HOST_W25Q_H
#define HOST_W25Q_H
#include <stdint.h>
int W25Qxx_IsReady(void);
void W25Qxx_Read(uint8_t *data,uint32_t address,uint32_t length);
void W25Qxx_Erase_Block(uint8_t block);
void W25Qxx_Write_Data(uint8_t *data,uint32_t address,uint32_t length);
#endif
