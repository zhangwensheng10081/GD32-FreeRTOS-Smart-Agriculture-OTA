#ifndef W25QXX_H
#define W25QXX_H
#include <stdint.h>
#define CS_DISENABLE gpio_bit_set(GPIOB,GPIO_PIN_12)
#define CS_ENABLE gpio_bit_reset(GPIOB,GPIO_PIN_12)
void W25Qxx_Init(void);
int W25Qxx_IsReady(void);
void W25Qxx_Wait_Busy(void);
void W25Qxx_Write_Enable(void);
void W25Qxx_Erase_Block(uint8_t block);
void W25Qxx_Write_Page(uint8_t *data,uint16_t page);
void W25Qxx_Write_Data(uint8_t *data,uint32_t addr,uint32_t len);
void W25Qxx_Read(uint8_t *data,uint32_t addr,uint32_t len);
#endif
