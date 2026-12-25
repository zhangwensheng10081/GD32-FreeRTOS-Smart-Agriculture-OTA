#ifndef __TIMER_H
#define __TIMER_H

#include "stdint.h"

typedef struct{
	uint32_t t1;
	uint32_t t2;
	uint32_t update;
	uint32_t presstime;
}TimerIC;

typedef struct{
	uint32_t  update;
	uint32_t  counter;
	uint32_t  dir;
	uint32_t  flag;
	uint32_t  counter1;
	uint32_t  counter2;
	uint32_t  counter3;
	uint32_t  counter4;
}MotorPwm;

#define KEY_STA   gpio_input_bit_get(GPIOA, GPIO_PIN_0)
#define WATER_STA gpio_input_bit_get(GPIOB, GPIO_PIN_8)
#define FIRE_STA  gpio_input_bit_get(GPIOB, GPIO_PIN_9)

extern TimerIC    key;
extern uint32_t   Water_Flag;
extern uint32_t   Fire_Flag;
extern uint32_t   Water_TimerCounter;
extern uint32_t   Fire_TimerCounter;
extern uint32_t   Soil_Moisture_Value;
extern MotorPwm   motor;
extern uint16_t   ch1[2];
extern uint16_t   ch2[2];
extern uint16_t   ch3[2];
extern uint16_t   ch4[2];

void TIM2_KeyCaptureInit(void);
void TIM4_CaptureInit(void);
void TIM3_MotorPWM(uint8_t, uint16_t);

#endif
