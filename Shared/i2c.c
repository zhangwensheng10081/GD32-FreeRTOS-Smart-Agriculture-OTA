/* 软件 I2C 总线 */
#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "i2c.h"
#ifdef USE_FREERTOS
#include "app_os.h"
#endif

void IIC_Init(void) {
    rcu_periph_clock_enable(RCU_GPIOB);
    gpio_bit_set(GPIOB,GPIO_PIN_6|GPIO_PIN_7);
    gpio_init(GPIOB,GPIO_MODE_OUT_OD,GPIO_OSPEED_2MHZ,GPIO_PIN_6|GPIO_PIN_7);
}
void IIC_Start(void)
{
#ifdef USE_FREERTOS
    BusTake();
#endif
    IIC_SCL_H;
	IIC_SDA_H;
	Delay_Us(2);
 	IIC_SDA_L;
}

void IIC_Stop(void)
{
	IIC_SDA_L;
	IIC_SCL_H;
 	Delay_Us(2);
	IIC_SDA_H;

#ifdef USE_FREERTOS
    BusGive();
#endif
}

uint8_t IIC_Wait_Ack(int16_t timeout) {
    IIC_SDA_H; Delay_Us(2); IIC_SCL_H; Delay_Us(2);
    while(READ_SDA && timeout>0) { Delay_Us(2); --timeout; }
    IIC_SCL_L;
    return timeout<=0;
}
void IIC_Send_Byte(uint8_t txd)
{
	int8_t i;

	for(i=7;i>=0;i--){
		IIC_SCL_L;
		if(txd&(0x01<<i))
			IIC_SDA_H;
		else
			IIC_SDA_L;
		Delay_Us(2);
		IIC_SCL_H;
		Delay_Us(2);
	}
	IIC_SCL_L;
	IIC_SDA_H;
}

uint8_t IIC_Read_Byte(uint8_t ack)
{
	int8_t i;
	uint8_t rxd;

	rxd = 0;
	for(i=7;i>=0;i--){
		IIC_SCL_L;
		Delay_Us(2);
		IIC_SCL_H;
		if(READ_SDA)
			rxd |= (0x01<<i);
		Delay_Us(2);
	}
	IIC_SCL_L;
	Delay_Us(2);
	if(ack){
		IIC_SDA_L;
		IIC_SCL_H;
		Delay_Us(2);
		IIC_SCL_L;
		IIC_SDA_H;
		Delay_Us(2);
	}else{
		IIC_SDA_H;
		IIC_SCL_H;
		Delay_Us(2);
		IIC_SCL_L;
		Delay_Us(2);
	}
	return rxd;
}
