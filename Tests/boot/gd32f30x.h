#ifndef HOST_STM32_H
#define HOST_STM32_H
#include <stdint.h>
#define USART0 ((void *)1)
#define SPI1 ((void *)2)
void usart_deinit(void *port);
void spi_i2s_deinit(void *port);
#endif
