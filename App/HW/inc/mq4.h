#ifndef __MQ4_H
#define __MQ4_H

#include "stdint.h"

#define MQ4_STA   gpio_input_bit_get(GPIOB, GPIO_PIN_3)

extern uint32_t MQ4_Flag;

void MQ4_Init(void);

#endif
