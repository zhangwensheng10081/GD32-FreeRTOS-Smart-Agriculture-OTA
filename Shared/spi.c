/* SPI 总线 */
#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "spi.h"
static uint8_t spi_ok=1;
int FlashSPI_IsReady(void) { return spi_ok; }
void FlashSPI_Init(void) {
    spi_parameter_struct cfg;
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_SPI1);
    gpio_bit_set(GPIOB, GPIO_PIN_12);
    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_12);
    gpio_init(GPIOB, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_13 | GPIO_PIN_15);
    gpio_init(GPIOB, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, GPIO_PIN_14);
    spi_i2s_deinit(SPI1);
    spi_struct_para_init(&cfg);
    cfg.device_mode=SPI_MASTER;
    cfg.trans_mode=SPI_TRANSMODE_FULLDUPLEX;
    cfg.frame_size=SPI_FRAMESIZE_8BIT;
    cfg.nss=SPI_NSS_SOFT;
    cfg.endian=SPI_ENDIAN_MSB;
    cfg.clock_polarity_phase=SPI_CK_PL_HIGH_PH_2EDGE;
    cfg.prescale=SPI_PSC_4;
    spi_init(SPI1,&cfg);
    spi_nss_internal_high(SPI1);
    spi_enable(SPI1);
}
static uint8_t transfer(uint8_t data)
{
    uint32_t start=HAL_GetTick();
    if(!spi_ok)return 0xFF;
    while(!(SPI_STAT(SPI1) & SPI_FLAG_TBE)) {
        if(HAL_GetTick()-start>10) { spi_ok=0; return 0xFF; }
    }
    SPI_DATA(SPI1)=data;
    while(!(SPI_STAT(SPI1) & SPI_FLAG_RBNE)) {
        if(HAL_GetTick()-start>10) { spi_ok=0; return 0xFF; }
    }
    return (uint8_t)SPI_DATA(SPI1);
}
void FlashSPI_WriteByte(uint8_t data) { (void)transfer(data); }
uint8_t FlashSPI_ReadByte(void) { return transfer(0xFF); }
void FlashSPI_Write(uint8_t *data,uint16_t len) { while(len--)FlashSPI_WriteByte(*data++); }
void FlashSPI_Read(uint8_t *data,uint16_t len) { while(len--)*data++=FlashSPI_ReadByte(); }
