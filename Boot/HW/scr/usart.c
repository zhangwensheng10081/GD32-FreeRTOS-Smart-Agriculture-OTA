/* 串口收发 */
#include "gd32f30x.h"
#include "usart.h"
void U1_Init(uint32_t baud) {
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART0);
    gpio_init(GPIOA,GPIO_MODE_AF_PP,GPIO_OSPEED_50MHZ,GPIO_PIN_9);
    usart_deinit(USART0);
    usart_baudrate_set(USART0,baud);
    usart_transmit_config(USART0,USART_TRANSMIT_ENABLE);
    usart_enable(USART0);
}
void u1_Txdata(char *data, uint16_t n) {
    while(n--) {
        while(!usart_flag_get(USART0,USART_FLAG_TBE)) {}
        usart_data_transmit(USART0,(uint8_t)*data++);
    }
    while(!usart_flag_get(USART0, USART_FLAG_TC)) {}
}
