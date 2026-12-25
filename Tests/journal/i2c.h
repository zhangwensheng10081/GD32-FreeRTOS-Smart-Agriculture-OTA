#ifndef TEST_I2C_H
#define TEST_I2C_H
#include <stdint.h>
void IIC_Start(void);
void IIC_Stop(void);
void IIC_Send_Byte(uint8_t byte);
uint8_t IIC_Wait_Ack(int16_t timeout);
uint8_t IIC_Read_Byte(uint8_t ack);
#endif
