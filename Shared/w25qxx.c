/* 外部 Flash 读写 */
#include "gd32f30x.h"
#include "main.h"
#include "w25qxx.h"
#include "spi.h"
#include "systick.h"
#include "ota_storage.h"
static uint8_t flash_ok=1;
int W25Qxx_IsReady(void) { return flash_ok && FlashSPI_IsReady(); }
static void address(uint8_t command,uint32_t addr)
{
    FlashSPI_WriteByte(command);
    FlashSPI_WriteByte((uint8_t)(addr>>16));
    FlashSPI_WriteByte((uint8_t)(addr>>8));
    FlashSPI_WriteByte((uint8_t)addr);
}
void W25Qxx_Init(void)
{
    uint8_t maker,type,capacity;
    CS_ENABLE; FlashSPI_WriteByte(0x9F);
    maker=FlashSPI_ReadByte(); type=FlashSPI_ReadByte(); capacity=FlashSPI_ReadByte(); CS_DISENABLE;
    flash_ok=FlashSPI_IsReady() && maker==0xEF && type==0x40 && capacity==0x17;
}
void W25Qxx_Wait_Busy(void)
{
    uint32_t start=HAL_GetTick();
    uint8_t status;
    if(!W25Qxx_IsReady())return;
    do {
        CS_ENABLE; FlashSPI_WriteByte(0x05); status=FlashSPI_ReadByte(); CS_DISENABLE;
        if(!FlashSPI_IsReady() || HAL_GetTick()-start>10000) { flash_ok=0; return; }
        OTA_WatchdogFeed();
#ifdef USE_FREERTOS
        if (status&1) HAL_Delay(1);
#endif
    } while(status&1);
}
void W25Qxx_Write_Enable(void)
{
    W25Qxx_Wait_Busy();
    if(!W25Qxx_IsReady())return;
    CS_ENABLE; FlashSPI_WriteByte(0x06); CS_DISENABLE;
}
void W25Qxx_Erase_Block(uint8_t block)
{
    if(block>=128) { flash_ok=0; return; }
    W25Qxx_Write_Enable();
    if(!W25Qxx_IsReady())return;
    CS_ENABLE; address(0xD8,(uint32_t)block*65536); CS_DISENABLE;
    W25Qxx_Wait_Busy();
}
void W25Qxx_Write_Data(uint8_t *data,uint32_t addr,uint32_t len)
{
    uint32_t n;
    if(addr>=0x800000UL || len>0x800000UL-addr) { flash_ok=0; return; }
    while(len) {
        n=256-(addr&255); if(n>len)n=len;
        W25Qxx_Write_Enable();
        if(!W25Qxx_IsReady())return;
        CS_ENABLE; address(0x02,addr); FlashSPI_Write(data,(uint16_t)n); CS_DISENABLE;
        W25Qxx_Wait_Busy();
        if(!W25Qxx_IsReady())return;
        addr+=n; data+=n; len-=n; OTA_WatchdogFeed();
    }
}
void W25Qxx_Write_Page(uint8_t *data,uint16_t page)
{ W25Qxx_Write_Data(data,(uint32_t)page*256,256); }
void W25Qxx_Read(uint8_t *data,uint32_t addr,uint32_t len)
{
    uint32_t n;
    if(addr>=0x800000UL || len>0x800000UL-addr) { flash_ok=0; return; }
    W25Qxx_Wait_Busy();
    if(!W25Qxx_IsReady())return;
    CS_ENABLE; address(0x03,addr);
    while(len) {
        n=len>256 ? 256 : len;
        FlashSPI_Read(data,(uint16_t)n); data+=n; len-=n;
    }
    CS_DISENABLE;
}
