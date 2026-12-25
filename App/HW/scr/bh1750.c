/* 光照采集 */
#include "gd32f30x.h"
#include "bh1750.h"
#include "systick.h"
#include "i2c.h"

double BH1750_Data(void)
{
    uint8_t dataH,dataL;

	IIC_Start();
    IIC_Send_Byte(BH1750_WADDR);
	IIC_Wait_Ack(500);
    IIC_Send_Byte(0x01);
    IIC_Wait_Ack(500);
    IIC_Stop();

	IIC_Start();
    IIC_Send_Byte(BH1750_WADDR);
	IIC_Wait_Ack(500);
    IIC_Send_Byte(0x23);
    IIC_Wait_Ack(500);
    IIC_Stop();

	HAL_Delay(20);

	IIC_Start();
    IIC_Send_Byte(BH1750_RADDR);
	IIC_Wait_Ack(500);
    dataH=IIC_Read_Byte(1);
	dataL=IIC_Read_Byte(0);
    IIC_Stop();

	return (dataH*256+dataL)/1.2;
}
