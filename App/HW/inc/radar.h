#ifndef __RADAR_H
#define __RADAR_H
#include "stdint.h"

#define RADAR_STA  gpio_input_bit_get(GPIOB, GPIO_PIN_5)

extern uint32_t Radar_Flag;

void Radar_Init(void);

#endif
