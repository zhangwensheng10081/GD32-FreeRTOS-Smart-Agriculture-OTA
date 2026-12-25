/* 设备参数读写 */
#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "i2c.h"
#include "eeprom.h"
#include "usart.h"
#include "ws2812b.h"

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
    info.Version[7]=0;
    if(info.Colour_Data>=7)info.Colour_Data=0;
    if(info.Colour_Bright>100)info.Colour_Bright=100;
    if(info.Colour_Power>1)info.Colour_Power=0;
    if(info.Body_Switch>1)info.Body_Switch=0;
    if(info.Soil_HighThreshold>4095 || info.Soil_LowThreshold>=info.Soil_HighThreshold) {
        info.Soil_HighThreshold=3000; info.Soil_LowThreshold=1500;
    }

	if(info.finger_admin != ADMIN_DATA){
		u1_printf("当前不存在管理员，请先添加管理员\r\n");
		u1_printf("按键时长10-15秒，可进行添加管理员操作\r\n");
		Event_Flag &=~ FINGER_ADMIN_EXIST;
	}else{
		u1_printf("当前版本号：%s\r\n\r\n",info.Version);
		u1_printf("当前已存在管理员\r\n\r\n");
		u1_printf("当前已存指纹数量：%d\r\n",info.finger_IDcounter);
		u1_printf("按键时长5-10秒，可进行添加指纹操作\r\n");
		u1_printf("按键时长大于20秒，可删除管理员并清空所有现有指纹库\r\n\r\n");
		u1_printf("按键时长2-5秒，WiFi模块配网\r\n\r\n");
		Event_Flag |= FINGER_ADMIN_EXIST;
	}

	if(info.Colour_Power == 1){
		u1_printf("恢复彩灯打开状态\r\n\r\n");
		WS2812B_SetData(clour_databuff[info.Colour_Data],info.Colour_Bright,4);
	}
	if(info.Body_Switch == 1){
		u1_printf("恢复人体雷达探测打开状态\r\n\r\n");
	}

	u1_printf("土壤湿度模块上限值：%d\r\n",info.Soil_HighThreshold);
	u1_printf("土壤湿度模块下限值：%d\r\n",info.Soil_LowThreshold);
}
