#ifndef __DHT11_H
#define __DHT11_H

#include "stdint.h"

#define DHT11_OUT(x) gpio_bit_write(GPIOB, GPIO_PIN_4, (bit_status)x)
#define	DHT11_IN     gpio_input_bit_get(GPIOB, GPIO_PIN_4)

void DHT11_Init(void);
uint8_t DHT11_Data(double *,double *);

#endif
