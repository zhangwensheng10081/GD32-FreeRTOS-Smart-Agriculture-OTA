#pragma once
#include <stdint.h>
void BusTake(void);
void BusGive(void);
void InputEdgeFromISR(uint32_t edges);
void SoilFromISR(uint16_t raw);
void SerialWakeFromISR(void);
void App_SetPump(uint32_t enabled);
void App_SetLimits(uint32_t low, uint32_t high);
void App_InitBoard(void);
void App_ProcessButton(uint32_t duration);
void App_SampleInputs(void);
#define INPUT_TOUCH 1U
#define INPUT_KEY 2U
#define INPUT_ALARM 4U
extern volatile uint32_t button_ms;

void App_OpenLock(void);
