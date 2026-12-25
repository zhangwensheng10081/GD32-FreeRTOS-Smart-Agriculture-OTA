/* 板级外设控制 */
#include "gd32f30x.h"
#include "main.h"
#include "app_os.h"
#include "led.h"
#include "buzzer.h"
#include "relay.h"
#include "ws2812b.h"
#include "systick.h"
#include "mq4.h"
#include "radar.h"
#include "timer.h"
#include "finger.h"
uint32_t Radar_Flag, MQ4_Flag;
uint32_t clour_databuff[7]={0xffffff,0xff0000,0x00ff00,0x0000ff,0x800080,0xffff00,0xffc0cb};
void GPIO_TogglePin(uint32_t port,uint16_t pin) {
    if(gpio_output_bit_get(port,pin))gpio_bit_reset(port,pin);else gpio_bit_set(port,pin);
}
void App_InitBoard(void) {
    rcu_periph_clock_enable(RCU_GPIOA);rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOC);rcu_periph_clock_enable(RCU_AF);
    gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP,ENABLE);
    gpio_bit_set(GPIOA,GPIO_PIN_11|GPIO_PIN_12|GPIO_PIN_15);
    gpio_bit_reset(GPIOA,GPIO_PIN_1|GPIO_PIN_8);
    gpio_init(GPIOA,GPIO_MODE_OUT_PP,GPIO_OSPEED_2MHZ,GPIO_PIN_11|GPIO_PIN_12|GPIO_PIN_15|GPIO_PIN_1);
    gpio_init(GPIOA,GPIO_MODE_OUT_PP,GPIO_OSPEED_50MHZ,GPIO_PIN_8);
    gpio_init(GPIOC,GPIO_MODE_OUT_PP,GPIO_OSPEED_2MHZ,GPIO_PIN_13);LED_OFF;
    gpio_init(GPIOB,GPIO_MODE_IPU,GPIO_OSPEED_2MHZ,GPIO_PIN_3);
    gpio_init(GPIOB,GPIO_MODE_IPD,GPIO_OSPEED_2MHZ,GPIO_PIN_5);
    gpio_init(GPIOA,GPIO_MODE_IPD,GPIO_OSPEED_2MHZ,GPIO_PIN_4);
    gpio_exti_source_select(GPIO_PORT_SOURCE_GPIOB,GPIO_PIN_SOURCE_3);
    gpio_exti_source_select(GPIO_PORT_SOURCE_GPIOA,GPIO_PIN_SOURCE_4);
    gpio_exti_source_select(GPIO_PORT_SOURCE_GPIOB,GPIO_PIN_SOURCE_5);
    exti_init(EXTI_3,EXTI_INTERRUPT,EXTI_TRIG_BOTH);
    exti_init(EXTI_4,EXTI_INTERRUPT,EXTI_TRIG_BOTH);
    exti_init(EXTI_5,EXTI_INTERRUPT,EXTI_TRIG_BOTH);
    nvic_irq_enable(EXTI3_IRQn,7,0);nvic_irq_enable(EXTI4_IRQn,7,0);nvic_irq_enable(EXTI5_9_IRQn,7,0);
    WS2812B_Close(4);
}
void EXTI3_IRQHandler(void){exti_interrupt_flag_clear(EXTI_3);InputEdgeFromISR(INPUT_ALARM);}
void EXTI4_IRQHandler(void){exti_interrupt_flag_clear(EXTI_4);InputEdgeFromISR(INPUT_TOUCH);}
void EXTI5_9_IRQHandler(void){exti_interrupt_flag_clear(EXTI_5);InputEdgeFromISR(INPUT_ALARM);}
void App_SampleInputs(void){
    Radar_Flag=!!RADAR_STA; MQ4_Flag=!MQ4_STA;Water_Flag=!WATER_STA;Fire_Flag=!!FIRE_STA;
}

void WS2812B_SetData(uint32_t rgb,int32_t bright,uint8_t count){
    uint32_t prev,word,mask,start,t;
    if(bright<0)bright=0;
    if(bright>100)bright=100;
    word=(((((rgb>>8)&255)*bright/100)<<16)|((((rgb>>16)&255)*bright/100)<<8)|((rgb&255)*bright/100));
    prev=__get_PRIMASK();__disable_irq();
    while(count--)for(mask=0x800000;mask;mask>>=1){
        t=(word&mask)?78U:34U;start=DWT->CYCCNT;GPIO_BOP(GPIOA)=GPIO_PIN_8;
        while((uint32_t)(DWT->CYCCNT-start)<t){} GPIO_BC(GPIOA)=GPIO_PIN_8;
        while((uint32_t)(DWT->CYCCNT-start)<128U){}
    }
    __set_PRIMASK(prev);Delay_Us(300);
}
void WS2812B_Close(uint8_t n){WS2812B_SetData(0,0,n);}
