#ifndef __USART_H
#define __USART_H

#include "stdio.h"
#include "stdarg.h"
#include "string.h"
#include "stdint.h"

#define U1_TXBUFF_SIZE     1024*1

extern uint8_t  U1_TxBuff[U1_TXBUFF_SIZE];

void U1_Init(uint32_t);
void u1_Txdata(char* ,uint16_t);

#endif
