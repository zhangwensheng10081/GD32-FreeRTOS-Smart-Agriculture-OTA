/* 设备参数读写 */
#include "gd32f30x.h"
#include "main.h"
#include "i2c.h"
#include "eeprom.h"
#include "systick.h"
#include "usart.h"

void EEprom_WriteOneByte(uint16_t WriteAddr,uint8_t DataToWrite)
{
    IIC_Start();
	IIC_Send_Byte(WADDR);
	IIC_Wait_Ack(100);
    IIC_Send_Byte(WriteAddr>>8);
	IIC_Wait_Ack(100);
	IIC_Send_Byte(WriteAddr);
	IIC_Wait_Ack(100);
	IIC_Send_Byte(DataToWrite);
	IIC_Wait_Ack(100);
    IIC_Stop();
	HAL_Delay(5);
}

void EEprom_ReadSequential(uint16_t ReadAddr,uint8_t *Redata,uint16_t Redatalen)
{
	uint16_t i;

	IIC_Start();
	IIC_Send_Byte(WADDR);
	IIC_Wait_Ack(100);
	IIC_Send_Byte(ReadAddr>>8);
	IIC_Wait_Ack(100);
	IIC_Send_Byte(ReadAddr);
	IIC_Wait_Ack(100);
	IIC_Start();
	IIC_Send_Byte(RADDR);
	IIC_Wait_Ack(100);
	for(i=0;i<(Redatalen-1);i++){
		Redata[i]=IIC_Read_Byte(1);
    }
	Redata[Redatalen-1]=IIC_Read_Byte(0);
    IIC_Stop();
	HAL_Delay(5);
}

void EEprom_ReadData(uint16_t addr, void *data, uint16_t len)
{
    uint8_t *ptr;

	ptr = data;
	EEprom_ReadSequential(addr,ptr,len);
}

void EEprom_WriteData(uint16_t addr, void *data, uint16_t len)
{
	uint16_t i;
	uint8_t *ptr;

	ptr = data;
	for(i=0;i<len;i++){
		EEprom_WriteOneByte(addr,ptr[i]);
		addr++;
	}
}

void EEprom_ReadInfo(void)
{
    memset(&info,0,INFO_STRUCT_LEN);
	EEprom_ReadData(0,&info,INFO_STRUCT_LEN);
}
