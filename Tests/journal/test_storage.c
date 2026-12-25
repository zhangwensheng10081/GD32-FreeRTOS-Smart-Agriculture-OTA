/* 升级记录掉电测试 */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gd32f30x.h"
#include "ota_storage.h"

#define EEPROM_SIZE 0x2000U
#define SLOT0 0x0200U
#define SLOT1 0x0280U
#define COMMIT_OFFSET ((uint16_t)offsetof(OTA_Record,commit))
#define RECORD_SIZE ((uint16_t)sizeof(OTA_Record))
#define MAX_EVENTS 2048U

static uint8_t eeprom[EEPROM_SIZE];
static struct { uint16_t addr; uint8_t value; } events[MAX_EVENTS];
static uint32_t event_count, write_transactions, fail_write_at;
static uint8_t write_byte_corrupt;
static uint8_t fail_read_a0, fail_read_a1;
static uint8_t tx_pos, tx_device, tx_mode;
static uint16_t tx_addr;
static uint8_t tx_data;

void HAL_Delay(uint32_t ms) { (void)ms; }
void W25Qxx_Read(uint8_t *data,uint32_t addr,uint32_t len) { (void)data; (void)addr; (void)len; }
int W25Qxx_IsReady(void) { return 1; }

void IIC_Start(void) { tx_pos=0; }
void IIC_Stop(void) { tx_pos=0; tx_mode=0; }
void IIC_Send_Byte(uint8_t byte)
{
    tx_pos++;
    if (tx_pos==1) {
        tx_device=byte;
        tx_mode=(byte==0xA0U)?1U:(byte==0xA1U)?2U:0U;
    } else if (tx_mode==1U && tx_pos==2) {
        tx_addr=(uint16_t)byte<<8;
    } else if (tx_mode==1U && tx_pos==3) {
        tx_addr|=byte;
    } else if (tx_mode==1U && tx_pos==4) {
        tx_data=byte;
    }
}
uint8_t IIC_Wait_Ack(int16_t timeout)
{
    (void)timeout;
    if (tx_device==0xA1U && tx_pos==1 &&
        ((tx_addr==SLOT0 && fail_read_a0) || (tx_addr==SLOT1 && fail_read_a1))) return 1U;
    if (tx_mode==1U && tx_pos==4) {
        write_transactions++;
        if (fail_write_at && write_transactions==fail_write_at) return 1U;
        assert(tx_addr<EEPROM_SIZE);
        eeprom[tx_addr]=tx_data;
        if (write_byte_corrupt) eeprom[tx_addr]^=1U;
        if (event_count<MAX_EVENTS) {
            events[event_count].addr=tx_addr;
            events[event_count].value=tx_data;
            event_count++;
        }
    }
    return 0;
}
uint8_t IIC_Read_Byte(uint8_t ack)
{
    uint8_t value;
    (void)ack;
    assert(tx_mode==2U);
    value=eeprom[tx_addr++];
    return value;
}

static void reset_faults(void)
{
    fail_write_at=write_transactions=event_count=0;
    write_byte_corrupt=0;
    fail_read_a0=fail_read_a1=0;
}
static void erase_eeprom(void)
{
    memset(eeprom,0xFF,sizeof(eeprom));
    reset_faults();
}
static void direct_record(uint16_t address,uint32_t sequence,const char *version)
{
    OTA_Record record;
    memset(&record,0,sizeof(record));
    record.magic=OTA_MAGIC; record.format=OTA_FORMAT;
    record.sequence=sequence; record.state=OTA_IDLE;
    record.commit=OTA_COMMIT;
    strncpy((char *)record.active.version,version,sizeof(record.active.version));
    record.record_crc=OTA_CRC32(0xFFFFFFFFUL,(uint8_t *)&record,
                                offsetof(OTA_Record,record_crc))^0xFFFFFFFFUL;
    memcpy(eeprom+address,&record,sizeof(record));
}
static int loaded_sequence(uint32_t expected)
{
    OTA_Record loaded;
    return OTA_Load(&loaded) && loaded.sequence==expected;
}
static void assert_old_slot_survives(const uint8_t *snapshot)
{
    OTA_Record loaded;
    assert(OTA_Load(&loaded)==1 && loaded.sequence==1);
    assert(memcmp(eeprom+SLOT0,snapshot+SLOT0,RECORD_SIZE)==0);
}
static void test_commit_last_and_roundtrip(void)
{
    OTA_Record record, next, loaded;
    uint32_t i, final_commit=0;
    erase_eeprom(); memset(&record,0,sizeof(record));
    record.state=OTA_IDLE; memcpy(record.active.version,"1.0",4);
    assert(OTA_Save(&record)==1 && record.sequence==1);
    assert(loaded_sequence(1));
    next=record; memcpy(next.candidate.version,"2.0",4); next.state=OTA_READY;
    reset_faults(); assert(OTA_Save(&next)==1 && next.sequence==2);
    assert(OTA_Load(&loaded)==1 && loaded.sequence==2 && loaded.state==OTA_READY);
    assert(event_count==RECORD_SIZE+4U);
    for(i=0;i+3<event_count;i++) {
        if(events[i].addr==SLOT1+COMMIT_OFFSET && events[i].value==0 &&
           events[i+1].addr==SLOT1+COMMIT_OFFSET+1 && events[i+1].value==0 &&
           events[i+2].addr==SLOT1+COMMIT_OFFSET+2 && events[i+2].value==0 &&
           events[i+3].addr==SLOT1+COMMIT_OFFSET+3 && events[i+3].value==0) break;
    }
    assert(i<event_count);
    final_commit=event_count-4U;
    assert(events[final_commit].addr==SLOT1+COMMIT_OFFSET && events[final_commit].value==0xFE);
    assert(events[final_commit+1].addr==SLOT1+COMMIT_OFFSET+1 && events[final_commit+1].value==0xCA);
    assert(events[final_commit+2].addr==SLOT1+COMMIT_OFFSET+2 && events[final_commit+2].value==0xDE);
    assert(events[final_commit+3].addr==SLOT1+COMMIT_OFFSET+3 && events[final_commit+3].value==0xC0);
    for(i=0;i<COMMIT_OFFSET;i++) {
        uint32_t j;
        for(j=0;j<final_commit;j++) if(events[j].addr==SLOT1+i) break;
        assert(j<final_commit);
    }
    puts("PASS: commit is published last and roundtrip verifies payload");
}
static void test_stale_sequence(void)
{
    OTA_Record record, stale; uint8_t before[EEPROM_SIZE];
    erase_eeprom(); memset(&record,0,sizeof(record));
    assert(OTA_Save(&record)==1); record.state=OTA_READY; assert(OTA_Save(&record)==1);
    memcpy(before,eeprom,sizeof(before)); stale=record; stale.sequence=1;
    assert(OTA_Save(&stale)==0); assert(!memcmp(before,eeprom,sizeof(eeprom)));
    puts("PASS: stale sequence update is rejected without EEPROM mutation");
}
static void test_crc_corruption_and_readback(void)
{
    OTA_Record first,next,loaded; uint8_t snapshot[EEPROM_SIZE]; uint32_t i;
    erase_eeprom(); memset(&first,0,sizeof(first)); assert(OTA_Save(&first)==1);
    next=first; next.state=OTA_READY; assert(OTA_Save(&next)==1);
    memcpy(snapshot,eeprom,sizeof(snapshot));
    for(i=0;i<RECORD_SIZE;i++) {
        memcpy(eeprom,snapshot,sizeof(eeprom)); eeprom[SLOT1+i]^=1U;
        assert(OTA_Load(&loaded)==1 && loaded.sequence==1);
    }
    memcpy(eeprom,snapshot,sizeof(eeprom)); eeprom[SLOT0]^=1; eeprom[SLOT1]^=1;
    assert(OTA_Load(&loaded)==0);
    memcpy(eeprom,snapshot,sizeof(eeprom)); reset_faults(); write_byte_corrupt=1;
    assert(OTA_Save(&next)==0); write_byte_corrupt=0;
    assert(OTA_Load(&loaded)==1 && loaded.sequence==2);
    puts("PASS: every record byte is protected and failed readback keeps active record");
}
static void test_power_fail_all_points(void)
{
    OTA_Record first,next; uint8_t snapshot[EEPROM_SIZE];
    uint32_t point;
    erase_eeprom(); memset(&first,0,sizeof(first)); assert(OTA_Save(&first)==1);
    next=first; next.state=OTA_READY; memcpy(next.candidate.version,"2.0",4);
    memcpy(snapshot,eeprom,sizeof(snapshot));

    for(point=1; point<=COMMIT_OFFSET+8U; point++) {
        memcpy(eeprom,snapshot,sizeof(eeprom)); reset_faults(); fail_write_at=point;
        assert(OTA_Save(&next)==0); assert_old_slot_survives(snapshot);
    }
    memcpy(eeprom,snapshot,sizeof(eeprom)); reset_faults();
    assert(OTA_Save(&next)==1); assert(loaded_sequence(2));
    puts("PASS: every single-byte power loss leaves the previous valid slot bootable");
}
static void test_first_save_partial_is_safe_stop(void)
{
    OTA_Record first, retry; uint32_t i;
    erase_eeprom(); memset(&first,0,sizeof(first));
    reset_faults(); fail_write_at=30;
    assert(OTA_Save(&first)==0);
    assert(OTA_Load(&retry)==0 && OTA_IsBlank()==0);
    retry=first; assert(OTA_Save(&retry)==0);
    for(i=0;i<RECORD_SIZE;i++) if(eeprom[SLOT0+i]!=0xFF) break;
    assert(i<RECORD_SIZE);
    puts("PASS: interrupted first journal write has no valid record and refuses unsafe retry");
}
static void test_read_failures(void)
{
    OTA_Record record, out;
    erase_eeprom(); memset(&record,0,sizeof(record)); assert(OTA_Save(&record)==1);
    record.state=OTA_READY; assert(OTA_Save(&record)==1);
    fail_read_a0=1; assert(OTA_Load(&out)==1 && out.sequence==2);
    fail_read_a0=0; fail_read_a1=1; assert(OTA_Load(&out)==1 && out.sequence==1);
    fail_read_a0=1; fail_read_a1=1; assert(OTA_Load(&out)==0);
    fail_read_a0=fail_read_a1=0; assert(OTA_Load(&out)==1 && out.sequence==2);
    puts("PASS: one-slot read failure falls back; both-slot failure is reported");
}
static void test_sequence_wrap(void)
{
    OTA_Record record, out;
    erase_eeprom(); direct_record(SLOT0,0xFFFFFFFEUL,"a"); direct_record(SLOT1,0xFFFFFFFFUL,"b");
    assert(OTA_Load(&out)==1 && out.sequence==0xFFFFFFFFUL);
    erase_eeprom(); direct_record(SLOT0,0xFFFFFFFFUL,"a"); direct_record(SLOT1,0UL,"b");
    assert(OTA_Load(&out)==1 && out.sequence==0UL);
    erase_eeprom(); direct_record(SLOT0,0UL,"a"); direct_record(SLOT1,0xFFFFFFFFUL,"b");
    assert(OTA_Load(&out)==1 && out.sequence==0UL);
    erase_eeprom(); direct_record(SLOT0,0xFFFFFFFFUL,"a");
    record.sequence=0xFFFFFFFFUL; record.state=OTA_READY;
    assert(OTA_Save(&record)==1 && record.sequence==0UL);
    assert(OTA_Load(&out)==1 && out.sequence==0UL);
    puts("PASS: sequence ordering handles normal stale values and uint32 wrap");
}
int main(void)
{
    test_commit_last_and_roundtrip();
    test_stale_sequence();
    test_crc_corruption_and_readback();
    test_power_fail_all_points();
    test_first_save_partial_is_safe_stop();
    test_read_failures();
    test_sequence_wrap();
    puts("ALL OTA journal host tests passed");
    return 0;
}
