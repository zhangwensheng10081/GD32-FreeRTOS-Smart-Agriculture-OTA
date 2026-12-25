#ifndef __ADC_H
#define __ADC_H

#include "stdint.h"

extern uint16_t   Soil_HighThreshold;
extern uint16_t   Soil_LowThreshold;

void ADC1_Init(void);

#endif
