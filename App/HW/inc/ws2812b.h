#pragma once
#include <stdint.h>
extern uint32_t clour_databuff[7];
void WS2812B_SetData(uint32_t,int32_t,uint8_t);
void WS2812B_Close(uint8_t);
