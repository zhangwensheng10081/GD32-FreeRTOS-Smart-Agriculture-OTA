/* 系统计时与延时 */
#include "gd32f30x.h"
#include "systick.h"
#ifdef USE_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#endif
SoftTimer soft_timer;
volatile uint32_t uwTick;
void SysTick_Init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT=0; DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
#ifndef USE_FREERTOS
    SysTick_Config(SystemCoreClock/1000U);
#endif
}
#ifndef USE_FREERTOS
void SysTick_Handler(void) { ++uwTick; }
#endif
uint32_t HAL_GetTick(void) {
#ifdef USE_FREERTOS
    return __get_IPSR()?xTaskGetTickCountFromISR():xTaskGetTickCount();
#else
    return uwTick;
#endif
}
void Delay_Us(uint16_t us) {
    uint32_t start=DWT->CYCCNT, cycles=(SystemCoreClock/1000000U)*us;
    while((uint32_t)(DWT->CYCCNT-start)<cycles) {}
}
void HAL_Delay(uint32_t ms) {
#ifdef USE_FREERTOS
    if(ms) vTaskDelay(pdMS_TO_TICKS(ms)+1U);
#else
    uint32_t start=uwTick; while(uwTick-start<=ms) {}
#endif
}
