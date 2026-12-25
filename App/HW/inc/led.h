#ifndef __LED_H
#define __LED_H
#include "gd32f30x.h"
#include "stdint.h"

#define LED_ON      gpio_bit_set(GPIOC, GPIO_PIN_13)

#define LED_OFF     gpio_bit_reset(GPIOC, GPIO_PIN_13)

#define LED_STA     gpio_output_bit_get(GPIOC, GPIO_PIN_13)

#define LED_TOGGLE  GPIO_TogglePin(GPIOC, GPIO_PIN_13)

void LED_Init(void);

void GPIO_TogglePin(uint32_t , uint16_t);

#endif
