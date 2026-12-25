#ifndef __BUZZER_H
#define __BUZZER_H

#include "stdint.h"

#define BUZZER_ON      gpio_bit_reset(GPIOA, GPIO_PIN_15);
#define BUZZER_OFF     gpio_bit_set(GPIOA, GPIO_PIN_15);
#define BUZZER_STA     gpio_output_bit_get(GPIOA, GPIO_PIN_15)
#define BUZZER_TOGGLE  GPIO_TogglePin(GPIOA, GPIO_PIN_15)

void Buzzer_Init(void);

#endif
