#ifndef __DELAY_H
#define __DELAY_H

#include "gd32f30x.h"
#include "stdint.h"

typedef struct{
	uint32_t LED_TimerCounter;
	uint32_t WS2812B_TimerCounter;
	uint32_t Buzzer_TimerCounter;
	uint32_t Relay1_TimerCounter;
	uint32_t Relay2_TimerCounter;
	uint32_t Usart1_TimerCounter;
	uint32_t DHT11_TimerCounter;
	uint32_t MQ4_TimerCounter;
	uint32_t Radar_TimerCounter;
	uint32_t Motor_TimerCounter;
	uint32_t BH1750_TimerCounter;
	uint32_t OLED_TimerCounter;
	uint32_t Ping_TimerCounter;
}SoftTimer;

extern __IO uint32_t uwTick;
extern SoftTimer soft_timer;

void SysTick_Init(void);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t);
void Delay_Us(uint16_t);

#endif
