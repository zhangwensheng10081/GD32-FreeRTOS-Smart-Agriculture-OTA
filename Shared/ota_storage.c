/* 升级记录和固件校验 */
#include "gd32f30x.h"
#include "ota_storage.h"
#include "i2c.h"
#include "systick.h"
#include "w25qxx.h"
#include <string.h>
#include <stddef.h>

#define SLOT0 0x0200U
#define SLOT1 0x0280U
static int send(uint8_t b) { IIC_Send_Byte(b); return IIC_Wait_Ack(100) == 0; }
static int read_record(uint16_t addr, void *out, uint16_t len)
{
    uint8_t *p = (uint8_t *)out;
    uint16_t i;
    IIC_Start();
    if (!send(0xA0) || !send((uint8_t)(addr>>8)) || !send((uint8_t)addr)) goto fail;
    IIC_Start();
    if (!send(0xA1)) goto fail;
    for (i=0; i<len; i++) p[i] = IIC_Read_Byte(i+1 < len);
    IIC_Stop();
    return 1;
fail:
    IIC_Stop();
    return 0;
}
static int write_bytes(uint16_t addr, const void *src, uint16_t len)
{
    const uint8_t *p = (const uint8_t *)src;
    uint16_t i;
    for (i=0; i<len; i++, addr++) {
        IIC_Start();
        if (!send(0xA0) || !send((uint8_t)(addr>>8)) || !send((uint8_t)addr) || !send(p[i])) {
            IIC_Stop(); return 0;
        }
        IIC_Stop();
        HAL_Delay(5);
        OTA_WatchdogFeed();
    }
    return 1;
}
uint32_t OTA_CRC32(uint32_t crc, const uint8_t *data, uint32_t length)
{
    uint32_t i;
    while (length--) {
        crc ^= *data++;
        for (i=0; i<8; i++) crc = (crc>>1) ^ ((crc&1) ? 0xEDB88320UL : 0);
    }
    return crc;
}
static int valid(const OTA_Record *r)
{
    return r->magic == OTA_MAGIC && r->format == OTA_FORMAT &&
        r->commit == OTA_COMMIT && r->state <= OTA_ROLLING_BACK &&
        r->record_crc == (OTA_CRC32(0xFFFFFFFFUL, (const uint8_t *)r,
                            offsetof(OTA_Record, record_crc)) ^ 0xFFFFFFFFUL);
}
static int newest(OTA_Record *a, OTA_Record *b, uint16_t *slot)
{
    int av = read_record(SLOT0, a, sizeof(*a)) && valid(a);
    int bv = read_record(SLOT1, b, sizeof(*b)) && valid(b);
    if (!av && !bv) return 0;
    if (!av || (bv && (int32_t)(b->sequence-a->sequence) > 0)) {
        *a = *b; *slot = SLOT1;
    } else *slot = SLOT0;
    return 1;
}
int OTA_Load(OTA_Record *out)
{
    OTA_Record a,b;
    uint16_t slot;
    if (!newest(&a,&b,&slot)) return 0;
    *out=a;
    return 1;
}
int OTA_IsBlank(void)
{
    OTA_Record a,b;
    const uint8_t *p;
    uint16_t i;
    if (!read_record(SLOT0,&a,sizeof(a)) || !read_record(SLOT1,&b,sizeof(b))) return 0;
    p=(const uint8_t *)&a;
    for (i=0;i<sizeof(a);i++) if (p[i]!=0xFF) return 0;
    p=(const uint8_t *)&b;
    for (i=0;i<sizeof(b);i++) if (p[i]!=0xFF) return 0;
    return 1;
}
int OTA_Save(OTA_Record *record)
{
    OTA_Record current, other, next, check;
    uint16_t active=0, dest;
    uint32_t zero=0;
    int exists=newest(&current,&other,&active);
    if (exists && record->sequence != current.sequence) return 0;
    if (!exists && !OTA_IsBlank()) return 0;
    next=*record;
    next.magic=OTA_MAGIC; next.format=OTA_FORMAT;
    next.sequence=exists ? current.sequence+1 : 1;
    next.commit=OTA_COMMIT;
    next.record_crc=OTA_CRC32(0xFFFFFFFFUL,(const uint8_t *)&next,
                        offsetof(OTA_Record,record_crc)) ^ 0xFFFFFFFFUL;
    dest=exists && active==SLOT0 ? SLOT1 : SLOT0;

    if (!write_bytes(dest+offsetof(OTA_Record,commit),&zero,4) ||
        !write_bytes(dest,&next,offsetof(OTA_Record,commit)) ||
        !write_bytes(dest+offsetof(OTA_Record,commit),&next.commit,4) ||
        !read_record(dest,&check,sizeof(check)) || !valid(&check) ||
        memcmp(&next,&check,sizeof(next))) return 0;
    *record=next;
    return 1;
}
uint32_t OTA_InternalCRC(uint32_t length)
{
    uint32_t offset=0, n, crc=0xFFFFFFFFUL;
    if (length<8 || length>OTA_APP_CAPACITY) return 0;
    while (offset<length) {
        n=length-offset; if(n>256)n=256;
        crc=OTA_CRC32(crc,(const uint8_t *)(uintptr_t)(OTA_APP_BASE+offset),n);
        offset+=n; OTA_WatchdogFeed();
    }
    return crc ^ 0xFFFFFFFFUL;
}
uint32_t OTA_ExternalCRC(uint32_t base, uint32_t length)
{
    uint8_t buffer[256];
    uint32_t offset=0,n,crc=0xFFFFFFFFUL;
    if (length<8 || length>OTA_APP_CAPACITY) return 0;
    while(offset<length) {
        n=length-offset; if(n>sizeof(buffer))n=sizeof(buffer);
        W25Qxx_Read(buffer,base+offset,n);
        if(!W25Qxx_IsReady())return 0;
        crc=OTA_CRC32(crc,buffer,n); offset+=n; OTA_WatchdogFeed();
    }
    return crc ^ 0xFFFFFFFFUL;
}
int OTA_VectorValid(const uint8_t *vectors, uint32_t length)
{
    uint32_t stack, reset;
    memcpy(&stack,vectors,4); memcpy(&reset,vectors+4,4);
    return length>=8 && length<=OTA_APP_CAPACITY && stack>0x20000000UL &&
        stack<=0x2000C000UL && !(stack&7) && (reset&1) &&
        (reset&~1UL)>=OTA_APP_BASE && (reset&~1UL)<OTA_APP_BASE+length;
}

#ifdef USE_FREERTOS
extern volatile uint8_t supervisor_online;
#endif
void OTA_WatchdogFeed(void) {
#ifdef USE_FREERTOS
    if(supervisor_online) return;
#endif
    fwdgt_counter_reload();
}
void OTA_WatchdogStart(void) {
    if (fwdgt_config(4095, FWDGT_PSC_DIV256) != SUCCESS) NVIC_SystemReset();
    fwdgt_counter_reload();
    fwdgt_enable();
}
