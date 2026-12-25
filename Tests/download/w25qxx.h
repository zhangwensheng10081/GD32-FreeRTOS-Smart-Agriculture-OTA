#include <stdint.h>
int W25Qxx_IsReady(void);
void W25Qxx_Erase_Block(uint8_t);
void W25Qxx_Write_Data(uint8_t *,uint32_t,uint32_t);
void W25Qxx_Read(uint8_t *,uint32_t,uint32_t);
