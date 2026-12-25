/* 启动程序入口 */
#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "usart.h"
#include "spi.h"
#include "w25qxx.h"
#include "i2c.h"
#include "eeprom.h"
#include "boot.h"
#include "ota_storage.h"

Info_CB info;

int main(void)
{

    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_bit_set(GPIOA, GPIO_PIN_11 | GPIO_PIN_12);
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_11 | GPIO_PIN_12);
    OTA_WatchdogStart();
    SysTick_Init();
    U1_Init(115200);
    IIC_Init();
    EEprom_ReadData(0, info.Version, sizeof(info.Version));
    OTA_WatchdogFeed();
    FlashSPI_Init();
    W25Qxx_Init();
    BootLoader_Branch();
    for (;;) { }
}
