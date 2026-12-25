/* 启动和回滚测试 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "main.h"
#include "ota_storage.h"
#include "boot.h"

Info_CB info;
static uint8_t external[8 * 65536];
static uint8_t old_image[133123], new_image[202777];
static OTA_Record persistent;
static int have_record, blank_record, save_failure, ready;
static int save_calls, save_fail_at;
static int erase_count, backup_count, writes_count;
static int cut_event, cut_count, event_hits;
static int backup_corrupt;
static jmp_buf escape;
static char stop_message[100];

enum { EXIT_JUMP=1, EXIT_POWER=2, EXIT_STOP=3 };
enum { EVENT_SAVE=1, EVENT_BACKUP_WRITE=2, EVENT_ERASE=3, EVENT_INTERNAL_WRITE=4 };
#define CHECK(c) do { if(!(c)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); exit(2); } } while(0)

static uint8_t *app(void) { return (uint8_t *)(uintptr_t)FLASH_A_ADDR; }
static void event(int type)
{
    if (cut_event == type && ++event_hits == cut_count) longjmp(escape,EXIT_POWER);
}

uint32_t OTA_CRC32(uint32_t crc,const uint8_t *data,uint32_t length)
{
    uint32_t bit;
    while(length--) {
        crc ^= *data++;
        for(bit=0;bit<8;bit++) crc=(crc>>1)^((crc&1)?0xEDB88320UL:0);
    }
    return crc;
}
uint32_t OTA_InternalCRC(uint32_t length)
{
    return OTA_CRC32(0xFFFFFFFFUL,app(),length)^0xFFFFFFFFUL;
}
uint32_t OTA_ExternalCRC(uint32_t base,uint32_t length)
{
    CHECK(base+length<=sizeof(external));
    return OTA_CRC32(0xFFFFFFFFUL,external+base,length)^0xFFFFFFFFUL;
}
int OTA_VectorValid(const uint8_t *vectors,uint32_t length)
{
    uint32_t stack,reset;
    memcpy(&stack,vectors,4); memcpy(&reset,vectors+4,4);
    return length>=8 && length<=OTA_APP_CAPACITY && stack>0x20000000UL
        && stack<=0x2000C000UL && !(stack&7) && (reset&1)
        && (reset&~1UL)>=OTA_APP_BASE && (reset&~1UL)<OTA_APP_BASE+length;
}
int OTA_Load(OTA_Record *record)
{
    if(!have_record)return 0;
    *record=persistent; return 1;
}
int OTA_IsBlank(void) { return blank_record; }
int OTA_Save(OTA_Record *record)
{
    ++save_calls;
    if(save_failure || (save_fail_at && save_calls==save_fail_at))return 0;
    ++record->sequence; persistent=*record; have_record=1; blank_record=0;
    event(EVENT_SAVE); return 1;
}
void OTA_WatchdogStart(void) { }
void OTA_WatchdogFeed(void) { }
int W25Qxx_IsReady(void) { return ready; }
void W25Qxx_Read(uint8_t *data,uint32_t address,uint32_t length)
{
    CHECK(address+length<=sizeof(external)); memcpy(data,external+address,length);
    if (backup_corrupt && address >= OTA_BACKUP_BASE && length) data[0] ^= 1;
}
void W25Qxx_Erase_Block(uint8_t block)
{
    CHECK(block>=4 && block<8); if(block==4)++backup_count; memset(external+block*65536,0xFF,65536);
}
void W25Qxx_Write_Data(uint8_t *data,uint32_t address,uint32_t length)
{
    CHECK(address>=OTA_BACKUP_BASE && address+length<=sizeof(external));
    memcpy(external+address,data,length); event(EVENT_BACKUP_WRITE);
}
uint8_t BoardFlash_Erase(uint16_t start,uint16_t count)
{
    uint16_t sector;
    CHECK(start==8 && count==120); ++erase_count;
    for(sector=0;sector<count;sector++) {
        memset(app()+sector*2048,0xFF,2048); event(EVENT_ERASE);
    }
    return 0;
}
uint8_t BoardFlash_Write(uint32_t address,uint32_t *data,uint32_t length)
{
    CHECK(address>=OTA_APP_BASE && address+length<=OTA_APP_BASE+OTA_APP_CAPACITY);
    CHECK(!(length&3)); ++writes_count;
    memcpy((void *)(uintptr_t)address,data,length); event(EVENT_INTERNAL_WRITE); return 0;
}
uint8_t Load_APP(uint32_t address)
{
    CHECK(address==OTA_APP_BASE);
    CHECK(OTA_VectorValid(app(),OTA_APP_CAPACITY));
    longjmp(escape,EXIT_JUMP); return 1;
}
void u1_Txdata(char *data,uint16_t length)
{
    size_t n=length<sizeof(stop_message)-1?length:sizeof(stop_message)-1;
    memcpy(stop_message,data,n);stop_message[n]=0;longjmp(escape,EXIT_STOP);
}
void usart_deinit(void *port) { (void)port; }
void spi_i2s_deinit(void *port) { (void)port; }

static OTA_Image image(const uint8_t *data,uint32_t length,const char *version)
{
    OTA_Image result; memset(&result,0,sizeof(result)); result.length=length;
    result.crc32=OTA_CRC32(0xFFFFFFFFUL,data,length)^0xFFFFFFFFUL;
    strncpy((char *)result.version,version,sizeof(result.version)-1);return result;
}
static void fill_image(uint8_t *data,uint32_t length,uint8_t pattern)
{
    uint32_t stack=0x2000C000,reset=OTA_APP_BASE+0x101;
    memset(data,pattern,length);memcpy(data,&stack,4);memcpy(data+4,&reset,4);
}
static void fresh(uint32_t state)
{
    memset(app(),0xFF,OTA_APP_CAPACITY);memcpy(app(),old_image,sizeof(old_image));
    memset(external,0xFF,sizeof(external));memcpy(external,new_image,sizeof(new_image));
    memset(&persistent,0,sizeof(persistent));persistent.state=state;
    persistent.active=image(old_image,sizeof(old_image),"1.0");
    persistent.candidate=image(new_image,sizeof(new_image),"2.0");
    ready=1;have_record=1;blank_record=0;save_failure=0;
    save_calls=save_fail_at=0;
    erase_count=backup_count=writes_count=cut_event=cut_count=event_hits=0;
    stop_message[0]=0;
}
static int boot(void)
{
    int reason=setjmp(escape);
    if(!reason) { BootLoader_Branch(); CHECK(0); }
    return reason;
}
static void test_install_and_rollback(void)
{
    fresh(OTA_READY); CHECK(boot()==EXIT_JUMP);
    CHECK(persistent.state==OTA_TRIAL && persistent.attempts==1);
    CHECK(erase_count==1 && backup_count==1);
    CHECK(!memcmp(app(),new_image,sizeof(new_image)));
    CHECK(app()[sizeof(new_image)]==0xFF);
    CHECK(!memcmp(external+OTA_BACKUP_BASE,old_image,sizeof(old_image)));
    CHECK(boot()==EXIT_JUMP);
    CHECK(persistent.state==OTA_IDLE && !persistent.attempts);
    CHECK(erase_count==2 && backup_count==1);
    CHECK(!memcmp(app(),old_image,sizeof(old_image)));
    CHECK(!memcmp(persistent.active.version,"1.0",3));
    CHECK(!memcmp(persistent.candidate.version,"2.0",3) && persistent.last_error!=0);
}
static void test_confirmation(void)
{
    fresh(OTA_READY); CHECK(boot()==EXIT_JUMP);
    persistent.active=persistent.candidate;memset(&persistent.candidate,0,sizeof(OTA_Image));
    persistent.state=OTA_IDLE;persistent.attempts=0;
    CHECK(boot()==EXIT_JUMP && erase_count==1 && backup_count==1);
    CHECK(!memcmp(app(),new_image,sizeof(new_image)));
}
static void test_invalid_source(void)
{
    fresh(OTA_READY); external[400]^=1; CHECK(boot()==EXIT_JUMP);
    CHECK(persistent.state==OTA_IDLE && erase_count==0 && backup_count==0);
    CHECK(!memcmp(persistent.candidate.version,"2.0",3) && persistent.last_error!=0);
    CHECK(!memcmp(app(),old_image,sizeof(old_image)));
    fresh(OTA_BACKING_UP); external[400]^=1; CHECK(boot()==EXIT_JUMP);
    CHECK(persistent.state==OTA_IDLE && erase_count==0 && backup_count==0);
    CHECK(!memcmp(persistent.candidate.version,"2.0",3) && persistent.last_error!=0);
    CHECK(!memcmp(app(),old_image,sizeof(old_image)));
    fresh(OTA_INSTALLING);persistent.backup=persistent.active;
    memcpy(external+OTA_BACKUP_BASE,old_image,sizeof(old_image));external[400]^=1;
    memset(app(),0,OTA_APP_CAPACITY);CHECK(boot()==EXIT_JUMP);
    CHECK(persistent.state==OTA_IDLE && erase_count==1 && backup_count==0);
    CHECK(!memcmp(persistent.candidate.version,"2.0",3) && persistent.last_error!=0);
    CHECK(!memcmp(app(),old_image,sizeof(old_image)));
}
static void test_backup_readback(void)
{
    fresh(OTA_READY); backup_corrupt=1;
    CHECK(boot()==EXIT_STOP);
    CHECK(erase_count==0 && backup_count==1);
    CHECK(persistent.state==OTA_BACKING_UP && !memcmp(app(),old_image,sizeof(old_image)));
    backup_corrupt=0;
}
static void test_power(int type,int occurrence,uint32_t expected_state)
{
    int previous_backup;
    fresh(OTA_READY);cut_event=type;cut_count=occurrence;
    CHECK(boot()==EXIT_POWER);CHECK(persistent.state==expected_state);
    previous_backup=backup_count;cut_event=0;CHECK(boot()==EXIT_JUMP);
    if(expected_state==OTA_TRIAL && persistent.state==OTA_IDLE) {
        CHECK(!memcmp(app(),old_image,sizeof(old_image)));
    } else {
        CHECK(persistent.state==OTA_TRIAL && persistent.attempts==1);
        CHECK(!memcmp(app(),new_image,sizeof(new_image)));
    }
    if(expected_state!=OTA_BACKING_UP && expected_state!=OTA_READY)CHECK(backup_count==previous_backup);
}
static void test_restore_power(void)
{
    fresh(OTA_READY);CHECK(boot()==EXIT_JUMP);
    cut_event=EVENT_INTERNAL_WRITE;cut_count=2;event_hits=0;
    CHECK(boot()==EXIT_POWER && persistent.state==OTA_ROLLING_BACK);
    cut_event=0;CHECK(boot()==EXIT_JUMP && persistent.state==OTA_IDLE);
    CHECK(!memcmp(app(),old_image,sizeof(old_image)) && backup_count==1);
}
static void test_metadata_failures(void)
{
    fresh(OTA_READY);save_failure=1;CHECK(boot()==EXIT_STOP);
    CHECK(erase_count==0 && backup_count==0 && !memcmp(app(),old_image,sizeof(old_image)));
    fresh(OTA_READY);save_fail_at=2;CHECK(boot()==EXIT_STOP);
    CHECK(persistent.state==OTA_BACKING_UP && erase_count==0 && backup_count==1);
    CHECK(!memcmp(app(),old_image,sizeof(old_image)));
    fresh(OTA_READY);CHECK(boot()==EXIT_JUMP);save_failure=1;
    CHECK(boot()==EXIT_STOP && persistent.state==OTA_TRIAL && erase_count==1);
    CHECK(!memcmp(app(),new_image,sizeof(new_image)));
    fresh(OTA_IDLE);have_record=0;blank_record=0;CHECK(boot()==EXIT_STOP);
    CHECK(erase_count==0 && backup_count==0);
    fresh(OTA_IDLE);have_record=0;blank_record=1;CHECK(boot()==EXIT_JUMP);
    CHECK(persistent.active.length==OTA_APP_CAPACITY && erase_count==0 && backup_count==0);
}
int main(void)
{
    void *memory=VirtualAlloc((void *)(uintptr_t)0x08000000,262144,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    CHECK(memory==(void *)(uintptr_t)0x08000000);
    fill_image(old_image,sizeof(old_image),0x31);fill_image(new_image,sizeof(new_image),0x73);
    test_install_and_rollback();test_confirmation();test_invalid_source();
    test_backup_readback();
    test_power(EVENT_BACKUP_WRITE,400,OTA_BACKING_UP);
    test_power(EVENT_SAVE,2,OTA_INSTALLING);
    test_power(EVENT_ERASE,23,OTA_INSTALLING);
    test_power(EVENT_INTERNAL_WRITE,520,OTA_INSTALLING);
    test_power(EVENT_SAVE,3,OTA_TRIAL);
    test_power(EVENT_SAVE,4,OTA_TRIAL);
    test_restore_power();test_metadata_failures();
    puts("PASS: actual boot.c install/confirm/rollback/corrupt-source/journal failure and 7 power-cut paths");
    VirtualFree(memory,0,MEM_RELEASE);return 0;
}
