/* 传感器采集 */
#include "gd32f30x.h"
#include "main.h"
#include "adc.h"
#include "app_os.h"
#include "systick.h"
void ADC1_Init(void) {
    rcu_periph_clock_enable(RCU_ADC0);
    rcu_adc_clock_config(RCU_CKADC_CKAPB2_DIV8);
    gpio_init(GPIOA,GPIO_MODE_AIN,GPIO_OSPEED_2MHZ,GPIO_PIN_5);
    adc_deinit(ADC0);
    adc_data_alignment_config(ADC0,ADC_DATAALIGN_RIGHT);
    adc_channel_length_config(ADC0,ADC_INSERTED_CHANNEL,1);
    adc_inserted_channel_config(ADC0,0,ADC_CHANNEL_5,ADC_SAMPLETIME_55POINT5);
    adc_external_trigger_source_config(ADC0,ADC_INSERTED_CHANNEL,ADC0_1_EXTTRIG_INSERTED_T1_TRGO);
    adc_external_trigger_config(ADC0,ADC_INSERTED_CHANNEL,ENABLE);
    adc_watchdog_threshold_config(ADC0,info.Soil_LowThreshold,info.Soil_HighThreshold);
    adc_watchdog_single_channel_enable(ADC0,ADC_CHANNEL_5);
    adc_enable(ADC0);Delay_Us(100);adc_calibration_enable(ADC0);
    adc_interrupt_flag_clear(ADC0,ADC_INT_FLAG_EOIC);
    adc_interrupt_enable(ADC0,ADC_INT_EOIC);
    nvic_irq_enable(ADC0_1_IRQn,7,0);
}
void ADC0_1_IRQHandler(void){
    if(adc_interrupt_flag_get(ADC0,ADC_INT_FLAG_EOIC)) {
        uint16_t raw=adc_inserted_data_read(ADC0,ADC_INSERTED_CHANNEL_0);
        adc_interrupt_flag_clear(ADC0,ADC_INT_FLAG_EOIC);
        adc_flag_clear(ADC0,ADC_FLAG_WDE);
        SoilFromISR(raw);
    }
}
