/* 温湿度采集 */
#include "gd32f30x.h"
#include "main.h"
#include "dht11.h"
#include "systick.h"

void DHT11_Init(void){
    gpio_bit_set(GPIOB,GPIO_PIN_4);
    gpio_init(GPIOB,GPIO_MODE_OUT_OD,GPIO_OSPEED_10MHZ,GPIO_PIN_4);
}
static uint8_t sample(double *temp,double *humi)
{
	int16_t timedata;
	uint8_t i,j;
	uint8_t buf[5];

	DHT11_OUT(1);
    timedata = 0;
	while((DHT11_IN == 1)&&(timedata<100)){
		Delay_Us(1);
		timedata++;
	}
	if(timedata>=100) return 1;
	timedata = 0;
	while((DHT11_IN == 0)&&(timedata<100)){
		Delay_Us(1);
		timedata++;
	}
	if(timedata>=100) return 2;

	for(i=0;i<5;i++){
		buf[i] = 0;
		for(j=0;j<8;j++){
			timedata = 0;
			while((DHT11_IN == 1)&&(timedata<100)){
				Delay_Us(1);
				timedata++;
			}
			if(timedata>=100) return 3;
			timedata = 0;
			while((DHT11_IN == 0)&&(timedata<100)){
				Delay_Us(1);
				timedata++;
			}
			if(timedata>=100) return 4;
			Delay_Us(40);
			buf[i] <<= 1;
			buf[i] |= DHT11_IN;
		}
	}
	if((buf[0]+buf[1]+buf[2]+buf[3])==buf[4])
	{
		*humi=(double)(buf[0]+buf[1]/10.0);
		*temp=(double)(buf[2]+buf[3]/10.0);
	}else return 5;

	return 0;
}

#include "FreeRTOS.h"
#include "task.h"
uint8_t DHT11_Data(double *t,double *h){
    uint8_t rc;
    DHT11_OUT(0); HAL_Delay(20);

    vTaskSuspendAll();rc=sample(t,h);xTaskResumeAll();return rc;
}
