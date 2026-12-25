/* 定时器配置 */
#include "gd32f30x.h"
#include "timer.h"
#include "app_os.h"
#include "systick.h"
uint32_t Water_Flag,Fire_Flag,Water_TimerCounter,Fire_TimerCounter,Soil_Moisture_Value;
volatile uint32_t button_ms;
static uint32_t pressed;
static uint8_t down;
static void counter(uint32_t timer,uint16_t div,uint16_t period){
    timer_parameter_struct cfg;
    timer_deinit(timer);timer_struct_para_init(&cfg);
    cfg.prescaler=div-1;cfg.period=period-1;
    timer_init(timer,&cfg);
}
static void capture(uint32_t timer,uint16_t ch,uint16_t pol){
    timer_ic_parameter_struct ic;
    timer_channel_input_struct_para_init(&ic);
    ic.icselection=TIMER_IC_SELECTION_DIRECTTI; ic.icprescaler=TIMER_IC_PSC_DIV1;
    ic.icfilter=15;ic.icpolarity=pol;
    timer_input_capture_config(timer,ch,&ic);
}
void TIM2_KeyCaptureInit(void){
    rcu_periph_clock_enable(RCU_TIMER1);
    gpio_init(GPIOA,GPIO_MODE_IN_FLOATING,GPIO_OSPEED_2MHZ,GPIO_PIN_0);
    counter(TIMER1,54000,10000);
    capture(TIMER1,TIMER_CH_0,TIMER_IC_POLARITY_RISING);
    timer_master_output_trigger_source_select(TIMER1,TIMER_TRI_OUT_SRC_UPDATE);
    timer_interrupt_flag_clear(TIMER1,TIMER_INT_FLAG_CH0);
    timer_interrupt_enable(TIMER1,TIMER_INT_CH0);
    nvic_irq_enable(TIMER1_IRQn,7,0);timer_enable(TIMER1);
}
void TIMER1_IRQHandler(void){
    timer_interrupt_flag_clear(TIMER1,TIMER_INT_FLAG_CH0);
    if(KEY_STA){pressed=HAL_GetTick();down=1;TIMER_CHCTL2(TIMER1)|=TIMER_CHCTL2_CH0P;}
    else {
        TIMER_CHCTL2(TIMER1)&=~TIMER_CHCTL2_CH0P;
        if(down){button_ms=HAL_GetTick()-pressed;down=0;InputEdgeFromISR(INPUT_KEY);}
    }
}
void TIM4_CaptureInit(void){
    rcu_periph_clock_enable(RCU_TIMER3);
    gpio_init(GPIOB,GPIO_MODE_IN_FLOATING,GPIO_OSPEED_2MHZ,GPIO_PIN_8|GPIO_PIN_9);
    counter(TIMER3,54000,10000);
    capture(TIMER3,TIMER_CH_2,WATER_STA?TIMER_IC_POLARITY_FALLING:TIMER_IC_POLARITY_RISING);
    capture(TIMER3,TIMER_CH_3,FIRE_STA?TIMER_IC_POLARITY_FALLING:TIMER_IC_POLARITY_RISING);
    timer_interrupt_flag_clear(TIMER3,TIMER_INT_FLAG_CH2|TIMER_INT_FLAG_CH3);
    timer_interrupt_enable(TIMER3,TIMER_INT_CH2|TIMER_INT_CH3);
    nvic_irq_enable(TIMER3_IRQn,7,0);timer_enable(TIMER3);
}
void TIMER3_IRQHandler(void){
    timer_interrupt_flag_clear(TIMER3,TIMER_INT_FLAG_CH2|TIMER_INT_FLAG_CH3);
    if(WATER_STA) TIMER_CHCTL2(TIMER3)|=TIMER_CHCTL2_CH2P; else TIMER_CHCTL2(TIMER3)&=~TIMER_CHCTL2_CH2P;
    if(FIRE_STA) TIMER_CHCTL2(TIMER3)|=TIMER_CHCTL2_CH3P; else TIMER_CHCTL2(TIMER3)&=~TIMER_CHCTL2_CH3P;
    InputEdgeFromISR(INPUT_ALARM);
}

MotorPwm motor;
static const uint16_t phases[4][2]={{100,0},{200,102},{300,202},{400,302}};
static uint8_t step[4];
static unsigned phase(unsigned ch){return !motor.dir && (ch==0 || ch==2)?2-ch:ch;}
void TIM3_MotorPWM(uint8_t dir,uint16_t num){
    timer_oc_parameter_struct oc;unsigned ch;
    static const uint16_t first[4]={1,100,200,300};
    if(!num)return;
    rcu_periph_clock_enable(RCU_TIMER2);timer_disable(TIMER2);
    gpio_init(GPIOA,GPIO_MODE_AF_PP,GPIO_OSPEED_50MHZ,GPIO_PIN_6|GPIO_PIN_7);
    gpio_init(GPIOB,GPIO_MODE_AF_PP,GPIO_OSPEED_50MHZ,GPIO_PIN_0|GPIO_PIN_1);
    counter(TIMER2,3002,401);motor.dir=dir;motor.flag=1;motor.counter=(uint32_t)num*512;motor.update=0;
    timer_channel_output_struct_para_init(&oc);oc.outputstate=TIMER_CCX_ENABLE;oc.ocpolarity=TIMER_OC_POLARITY_HIGH;
    for(ch=0;ch<4;++ch){
        step[ch]=0;timer_channel_output_config(TIMER2,ch,&oc);
        timer_channel_output_mode_config(TIMER2,ch,TIMER_OC_MODE_TOGGLE);
        timer_channel_output_pulse_value_config(TIMER2,ch,first[phase(ch)]);
    }
    TIMER_INTF(TIMER2)=0;timer_interrupt_enable(TIMER2,TIMER_INT_UP|TIMER_INT_CH0|TIMER_INT_CH1|TIMER_INT_CH2|TIMER_INT_CH3);
    nvic_irq_enable(TIMER2_IRQn,7,0);timer_enable(TIMER2);
}
void TIMER2_IRQHandler(void){
    unsigned ch;
    if(timer_interrupt_flag_get(TIMER2,TIMER_INT_FLAG_UP)){
        timer_interrupt_flag_clear(TIMER2,TIMER_INT_FLAG_UP);
        if(++motor.update>=motor.counter){
            timer_disable(TIMER2);timer_deinit(TIMER2);motor.flag=0;
            soft_timer.Motor_TimerCounter=HAL_GetTick();return;
        }
    }
    for(ch=0;ch<4;ch++)if(timer_interrupt_flag_get(TIMER2,TIMER_INT_FLAG_CH0<<ch)){
        timer_interrupt_flag_clear(TIMER2,TIMER_INT_FLAG_CH0<<ch);
        timer_channel_output_pulse_value_config(TIMER2,ch,phases[phase(ch)][step[ch]++&1]);
    }
}
