#ifndef __FINGER_H
#define __FINGER_H

#include "stdint.h"

#define Finger_STA     gpio_input_bit_get(GPIOA, GPIO_PIN_4)
#define Finger_ADR     0x00000001
#define Finger_NumMax  3

#define FRAME_HEADER   0xEF01
#define FRAME_SIGN_CMD 0x01

extern uint32_t  Finger_Num;

void Finger_Init(void);
void Finger_ActiveEvent(void);
void Finger_PassiveEvent(uint8_t *, uint16_t);
void U1_FingerEvent(uint8_t *, uint16_t);

#endif
