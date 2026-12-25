#ifndef SPI_H
#define SPI_H
#include <stdint.h>
void FlashSPI_Init(void);
int FlashSPI_IsReady(void);
void FlashSPI_WriteByte(uint8_t data);
uint8_t FlashSPI_ReadByte(void);
void FlashSPI_Write(uint8_t *data,uint16_t len);
void FlashSPI_Read(uint8_t *data,uint16_t len);
#endif
