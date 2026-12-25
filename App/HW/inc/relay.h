#ifndef __RELAY_H
#define __RELAY_H

#include "stdint.h"

#define RELAY1_ON      gpio_bit_reset(GPIOA, GPIO_PIN_11);
#define RELAY1_OFF     gpio_bit_set(GPIOA, GPIO_PIN_11);
#define RELAY2_ON      gpio_bit_reset(GPIOA, GPIO_PIN_12);
#define RELAY2_OFF     gpio_bit_set(GPIOA, GPIO_PIN_12);
#define RELAY3_ON      gpio_bit_reset(GPIOC, GPIO_PIN_14);
#define RELAY3_OFF     gpio_bit_set(GPIOC, GPIO_PIN_14);
#define RELAY3_STA     gpio_output_bit_get(GPIOC, GPIO_PIN_14)
#define RELAY4_ON      gpio_bit_reset(GPIOC, GPIO_PIN_15);
#define RELAY4_OFF     gpio_bit_set(GPIOC, GPIO_PIN_15);
#define RELAY4_STA     gpio_output_bit_get(GPIOC, GPIO_PIN_15)
#define RELAY1_TOGGLE  GPIO_TogglePin(GPIOA, GPIO_PIN_11)
#define RELAY2_TOGGLE  GPIO_TogglePin(GPIOA, GPIO_PIN_12)
#define RELAY1_STA     gpio_output_bit_get(GPIOA, GPIO_PIN_11)
#define RELAY2_STA     gpio_output_bit_get(GPIOA, GPIO_PIN_12)

void Relay_Init(void);

#endif
