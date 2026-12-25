#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

void U1_Init(uint32_t baud);
void U2_Init(uint32_t baud);
void U3_Init(uint32_t baud);
void u1_printf(char *fmt,...);
void u2_printf(char *fmt,...);
void u3_printf(char *fmt,...);
void u2_TxDataBuf(uint8_t *data,uint32_t len);
void u3_TxData(uint8_t *data,uint16_t len);
uint16_t SerialRead(unsigned port,uint8_t *out,uint16_t capacity);
void SerialFlushNetwork(void);
