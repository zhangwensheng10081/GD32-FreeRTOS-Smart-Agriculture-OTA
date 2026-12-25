/* 串口收发 */
#include "gd32f30x.h"
#include "usart.h"
#include "app_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

typedef struct {
    uint32_t uart;
    dma_channel_enum rx,tx;
    uint8_t *storage;
    uint16_t size, slots;
    volatile uint16_t length[6];
    volatile uint8_t head, tail;
    volatile uint32_t dropped;
    SemaphoreHandle_t done;
} Serial;
static uint8_t console[4][256], wifi[6][1024], finger[4][128];
static Serial lines[3]={
    {USART0,DMA_CH4,DMA_CH3,&console[0][0],256,4},
    {USART1,DMA_CH5,DMA_CH6,&wifi[0][0],1024,6},
    {USART2,DMA_CH2,DMA_CH1,&finger[0][0],128,4}
};
static void arm_rx(Serial *s) {
    dma_flag_clear(DMA0,s->rx,DMA_FLAG_G);
    dma_memory_address_config(DMA0,s->rx,(uint32_t)(s->storage+s->size*s->head));
    dma_transfer_number_config(DMA0,s->rx,s->size);
    dma_channel_enable(DMA0,s->rx);
}
static void setup(unsigned i, uint32_t baud) {
    static const rcu_periph_enum clocks[]={RCU_USART0,RCU_USART1,RCU_USART2};
    static const uint32_t tx_pins[]={GPIO_PIN_9,GPIO_PIN_2,GPIO_PIN_10};
    uint32_t port=i==2?GPIOB:GPIOA;
    Serial *s=lines+i;
    dma_parameter_struct cfg;
    s->done=xSemaphoreCreateBinary(); configASSERT(s->done);
    rcu_periph_clock_enable(clocks[i]); rcu_periph_clock_enable(RCU_DMA0);
    gpio_init(port,GPIO_MODE_AF_PP,GPIO_OSPEED_50MHZ,tx_pins[i]);
    gpio_init(port,GPIO_MODE_IN_FLOATING,GPIO_OSPEED_50MHZ,tx_pins[i]<<1);
    usart_deinit(s->uart); usart_baudrate_set(s->uart,baud);
    usart_receive_config(s->uart,USART_RECEIVE_ENABLE);
    usart_transmit_config(s->uart,USART_TRANSMIT_ENABLE);
    dma_struct_para_init(&cfg);
    cfg.periph_addr=(uint32_t)&USART_DATA(s->uart);
    cfg.periph_width=DMA_PERIPHERAL_WIDTH_8BIT; cfg.memory_width=DMA_MEMORY_WIDTH_8BIT;
    cfg.periph_inc=DMA_PERIPH_INCREASE_DISABLE; cfg.memory_inc=DMA_MEMORY_INCREASE_ENABLE;
    cfg.priority=DMA_PRIORITY_HIGH;
    cfg.memory_addr=(uint32_t)s->storage; cfg.number=s->size;
    cfg.direction=DMA_PERIPHERAL_TO_MEMORY;
    dma_deinit(DMA0,s->rx); dma_init(DMA0,s->rx,&cfg);
    dma_interrupt_enable(DMA0,s->rx,DMA_INT_FTF | DMA_INT_ERR);
    cfg.direction=DMA_MEMORY_TO_PERIPHERAL;
    dma_deinit(DMA0,s->tx); dma_init(DMA0,s->tx,&cfg);
    dma_interrupt_enable(DMA0,s->tx,DMA_INT_FTF | DMA_INT_ERR);
    nvic_irq_enable((uint8_t)(USART0_IRQn+i),6,0);
    nvic_irq_enable((uint8_t)(DMA0_Channel0_IRQn+s->rx),6,0);
    nvic_irq_enable((uint8_t)(DMA0_Channel0_IRQn+s->tx),6,0);
    arm_rx(s);
    usart_dma_receive_config(s->uart,USART_DENR_ENABLE);
    usart_dma_transmit_config(s->uart,USART_DENT_ENABLE);
    usart_interrupt_enable(s->uart,USART_INT_IDLE);
    usart_enable(s->uart);
}
void U1_Init(uint32_t b){setup(0,b);}
void U2_Init(uint32_t b){setup(1,b);}
void U3_Init(uint32_t b){setup(2,b);}
static void receive(Serial *s,int idle) {
    uint16_t len;
    uint8_t next;
    if(idle) {
        if(!usart_interrupt_flag_get(s->uart,USART_INT_FLAG_IDLE))return;
        (void)USART_STAT0(s->uart); (void)USART_DATA(s->uart);
    } else if(!dma_flag_get(DMA0,s->rx,DMA_FLAG_G)) return;
    dma_channel_disable(DMA0,s->rx);
    len=(uint16_t)(s->size-dma_transfer_number_get(DMA0,s->rx));
    next=(uint8_t)((s->head+1U)%s->slots);
    if(dma_flag_get(DMA0,s->rx,DMA_FLAG_ERR) || next==s->tail) ++s->dropped;
    else if(len){s->length[s->head]=len; __DMB(); s->head=next;}
    arm_rx(s);
    if(len) SerialWakeFromISR();
}
static void sent(Serial *s) {
    BaseType_t ready=pdFALSE;
    if(!dma_flag_get(DMA0,s->tx,DMA_FLAG_G))return;
    dma_channel_disable(DMA0,s->tx);
    if(dma_flag_get(DMA0,s->tx,DMA_FLAG_ERR))++s->dropped;
    dma_flag_clear(DMA0,s->tx,DMA_FLAG_G);
    xSemaphoreGiveFromISR(s->done,&ready); portYIELD_FROM_ISR(ready);
}
void USART0_IRQHandler(void){receive(&lines[0],1);}
void USART1_IRQHandler(void){receive(&lines[1],1);}
void USART2_IRQHandler(void){receive(&lines[2],1);}
void DMA0_Channel4_IRQHandler(void){receive(&lines[0],0);}
void DMA0_Channel5_IRQHandler(void){receive(&lines[1],0);}
void DMA0_Channel2_IRQHandler(void){receive(&lines[2],0);}
void DMA0_Channel3_IRQHandler(void){sent(&lines[0]);}
void DMA0_Channel6_IRQHandler(void){sent(&lines[1]);}
void DMA0_Channel1_IRQHandler(void){sent(&lines[2]);}
uint16_t SerialRead(unsigned port,uint8_t *out,uint16_t cap) {
    Serial *s=&lines[port-1U]; uint16_t n;
    if(s->head==s->tail)return 0;
    __DMB(); n=s->length[s->tail];
    if(n>=cap) {n=0; ++s->dropped;}
    memcpy(out,s->storage+s->size*s->tail,n);out[n]=0;
    __DMB();s->tail=(uint8_t)((s->tail+1U)%s->slots);return n;
}
void SerialFlushNetwork(void) {
    Serial *s=&lines[1];
    taskENTER_CRITICAL();dma_channel_disable(DMA0,s->rx);
    s->head=s->tail=0;arm_rx(s);taskEXIT_CRITICAL();
}

static void transmit(Serial *s,const void *data,uint32_t len) {
    if(!len || len>65535 || !s->done)return;
    dma_channel_disable(DMA0,s->tx);dma_flag_clear(DMA0,s->tx,DMA_FLAG_G);
    (void)xSemaphoreTake(s->done,0);
    dma_memory_address_config(DMA0,s->tx,(uint32_t)data);
    dma_transfer_number_config(DMA0,s->tx,len);dma_channel_enable(DMA0,s->tx);
    if(xSemaphoreTake(s->done,pdMS_TO_TICKS(500))!=pdPASS) {
        dma_channel_disable(DMA0,s->tx);++s->dropped;
    }
}
static void text(Serial *s,char *fmt,va_list args) {
    char line[384];int n=vsnprintf(line,sizeof(line),fmt,args);
    if(n>0 && n<(int)sizeof(line))transmit(s,line,(uint32_t)n);
}
void u1_printf(char *fmt,...){va_list a;va_start(a,fmt);text(&lines[0],fmt,a);va_end(a);}
void u2_printf(char *fmt,...){va_list a;va_start(a,fmt);text(&lines[1],fmt,a);va_end(a);}
void u3_printf(char *fmt,...){va_list a;va_start(a,fmt);text(&lines[2],fmt,a);va_end(a);}
void u2_TxDataBuf(uint8_t *data,uint32_t n){transmit(&lines[1],data,n);}
void u3_TxData(uint8_t *data,uint16_t n){transmit(&lines[2],data,n);}
