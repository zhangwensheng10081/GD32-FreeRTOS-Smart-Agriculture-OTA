/* 下载和校验测试 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "main.h"
#include "wifi.h"
#include "mqtt.h"
#include "ota_download.h"
#include "utils_md5.h"

uint32_t Event_Flag;
OTA_CB ota;
Token_CB token={"token"};
static uint32_t now,save_count,reboots,network_resets,checks,writes,total_write;
static uint8_t external[0x80000],firmware[OTA_APP_CAPACITY+1];
static OTA_Record persistent;
static int storage_ok=1,driver_ok=1,write_corrupt=0;
static uint32_t request_start,request_end;
static uint32_t limit_write;

uint32_t HAL_GetTick(void) { return now; }
void OTA_WatchdogFeed(void) { }
void u1_printf(char *s,...) { (void)s; }
void WiFi_Reset(void) { network_resets++; }
void WiFi_CheckOTATask(void) { checks++; OTA_HTTPRequestBegin(OTA_HTTP_CHECK); }
void NVIC_SystemReset(void) { reboots++; }
void u2_TxDataBuf(uint8_t *data,uint32_t size)
{
    char copy[512],*range;
    assert(size<sizeof(copy)); memcpy(copy,data,size); copy[size]=0;
    range=strstr(copy,"Range: bytes="); assert(range);
    assert(sscanf(range,"Range: bytes=%u-%u",&request_start,&request_end)==2);
    assert(!strcmp(copy+size-4,"\r\n\r\n"));
}
int OTA_Load(OTA_Record *r) { if(!storage_ok) return 0; *r=persistent; return 1; }
int OTA_Save(OTA_Record *r)
{
    assert(r->state==OTA_READY && r->sequence==persistent.sequence);
    assert(!memcmp(&r->backup,&persistent.backup,sizeof(r->backup)));
    if(!storage_ok) return 0;
    r->sequence++; persistent=*r; save_count++; return 1;
}
int W25Qxx_IsReady(void) { return driver_ok; }
void W25Qxx_Erase_Block(uint8_t n) { assert(n<4); memset(external+65536*n,255,65536); }
void W25Qxx_Write_Data(uint8_t *data,uint32_t addr,uint32_t n)
{
    assert(n<=256 && addr+n<=limit_write); memcpy(external+addr,data,n);
    if(write_corrupt) external[addr]^=1;
    writes++; total_write+=n;
}
void W25Qxx_Read(uint8_t *out,uint32_t addr,uint32_t n)
{ assert(addr+n<=sizeof(external)); memcpy(out,external+addr,n); }
uint32_t OTA_CRC32(uint32_t crc,const uint8_t *p,uint32_t n)
{
    uint32_t i;
    while(n--) { crc^=*p++; for(i=0;i<8;i++) crc=(crc>>1)^((crc&1)?0xEDB88320UL:0); }
    return crc;
}
uint32_t OTA_ExternalCRC(uint32_t addr,uint32_t n)
{ return OTA_CRC32(0xFFFFFFFFUL,external+addr,n)^0xFFFFFFFFUL; }
int OTA_VectorValid(const uint8_t *p,uint32_t n)
{
    uint32_t stack,reset; memcpy(&stack,p,4); memcpy(&reset,p+4,4);
    return stack>0x20000000UL && stack<=0x2000C000UL && !(stack&7) &&
           (reset&1) && (reset&~1UL)>=OTA_APP_BASE && (reset&~1UL)<OTA_APP_BASE+n;
}
static void initialise(uint32_t length)
{
    uint32_t i,stack=0x2000C000UL,reset=OTA_APP_BASE+9;
    Event_Flag=63; now=0; save_count=reboots=network_resets=checks=writes=total_write=0;
    storage_ok=driver_ok=1; write_corrupt=0;
    memset(&persistent,0,sizeof(persistent)); persistent.sequence=5;
    persistent.state=OTA_IDLE; memcpy(persistent.active.version,"1.0",4);
    persistent.active.length=999; persistent.backup.length=77;
    persistent.backup.crc32=0xFFAAAA;
    memcpy(persistent.backup.version,"0.9",4);
    limit_write=length;
    for(i=0;i<sizeof(firmware);i++) firmware[i]=(uint8_t)(i*37);
    memcpy(firmware,&stack,4); memcpy(firmware+4,&reset,4);
    firmware[10]=0; firmware[11]='\r'; firmware[12]='\n'; firmware[13]='\r'; firmware[14]='\n';
    OTA_HTTPRequestBegin(OTA_HTTP_CHECK);
}
static void stream(uint8_t *p,uint32_t n,uint32_t split)
{
    uint32_t count;
    while(n) {
        count=n<split?n:split;
        OTAServer_ProcessData(p,(uint16_t)count); p+=count; n-=count; now++;
        if(network_resets) return;
    }
}
static void json_reply(const char *body,uint32_t split)
{
    uint8_t packet[800]; int header,n=(int)strlen(body);
    header=snprintf((char *)packet,sizeof(packet),
        "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n",n);
    memcpy(packet+header,body,n); stream(packet,(uint32_t)(header+n),split);
}
static void task(uint32_t length,int bad_md5,uint32_t split)
{
    uint8_t md5[16]; char hex[33],body[300]; unsigned i;
    utils_md5(firmware,length,md5); if(bad_md5) md5[0]^=1;
    for(i=0;i<16;i++) sprintf(hex+i*2,"%02x",md5[i]);
    snprintf(body,sizeof(body),
        "{\"data\":{\"target\":\"2.0\",\"tid\":123,\"size\":%u,\"md5\":\"%s\",\"status\":1},\"msg\":\"succ\",\"code\":0}",length,hex);
    json_reply(body,split);
}
static void range_reply(uint32_t start,uint32_t end,uint32_t length,uint32_t split)
{
    uint8_t packet[600]; int header;
    header=snprintf((char *)packet,sizeof(packet),
        "HTTP/1.1 206 Partial Content\r\ncontent-length: %u\r\nContent-Range: bytes %u-%u/%u\r\n\r\n",
        end-start+1,start,end,length);
    memcpy(packet+header,firmware+start,end-start+1);
    stream(packet,(uint32_t)header+end-start+1,split);
}
int main(void)
{
    uint32_t split,i;
    for(split=1;split<=97;split+=8) {
        initialise(300); task(300,0,split);
        assert(request_start==0 && request_end==255 && !network_resets);
        range_reply(0,255,300,split);
        assert(request_start==256 && request_end==299 && !network_resets);
        range_reply(256,299,300,split);
        assert(reboots==1 && save_count==1 && writes==2 && total_write==300);
        assert(!memcmp(external,firmware,300) && external[300]==255);
        assert(persistent.candidate.length==300 && !strcmp((char *)persistent.candidate.version,"2.0"));
    }
    puts("PASS: HTTP fragmentation, binary NUL/CRLF, 44-byte tail, verified READY commit");
    initialise(17); task(17,0,1); assert(request_end==16);
    range_reply(0,16,17,1); assert(reboots==1 && total_write==17 && external[17]==255);
    puts("PASS: one-page 17-byte image writes exact tail length");
    initialise(300); task(300,1,7); range_reply(0,255,300,9); range_reply(256,299,300,11);
    assert(network_resets==1 && reboots==0 && save_count==0 && Event_Flag==0);
    puts("PASS: MD5 mismatch aborts without metadata commit or reboot");
    initialise(300); task(300,0,7); range_reply(1,255,300,9);
    assert(network_resets==1 && writes==0 && save_count==0);
    puts("PASS: unexpected range rejected before flash write");
    initialise(300); task(300,0,7); write_corrupt=1; range_reply(0,255,300,9);
    assert(network_resets==1 && reboots==0 && save_count==0);
    puts("PASS: flash readback mismatch aborts");
    initialise(300); OTA_HTTPRequestBegin(OTA_HTTP_CONNECT); now=30000; OTA_DownloadPoll();
    assert(network_resets==1 && Event_Flag==0);
    initialise(300); now=10000; OTA_DownloadPoll(); assert(network_resets==1);
    initialise(300); task(300,0,1);
    for(i=0;i<31;i++) {
        uint8_t b='H'; now=i*1000; if(i==0) b='H';

        OTAServer_ProcessData(&b,1); OTA_DownloadPoll();
        if(network_resets) break;
    }
    assert(network_resets==1 && save_count==0);
    puts("PASS: connect, stalled response and slow-drip absolute timeouts");
    initialise(300); persistent.last_error=42; memcpy(persistent.candidate.version,"2.0",4);
    task(300,0,1); assert(network_resets==1 && writes==0 && save_count==0);
    initialise(300); persistent.state=OTA_TRIAL; task(300,0,1);
    assert(network_resets==1 && writes==0 && save_count==0);
    puts("PASS: rejected failed version and TRIAL download");
    initialise(300); OTA_HTTPRequestBegin(OTA_HTTP_VERSION);
    json_reply("{\"code\":0,\"msg\":\"succ\"}",1); assert(checks==1 && !network_resets);
    json_reply("{\"msg\":\"not exist\"}",1); assert(network_resets==1 && Event_Flag==0);
    puts("PASS: version/check transition and no-task return to MQTT");
    initialise(300); task(300,0,1); firmware[4]=0;

    initialise(300); firmware[4]=0; firmware[5]=0; firmware[6]=0; firmware[7]=0;
    task(300,0,1); range_reply(0,255,300,2); range_reply(256,299,300,3);
    assert(network_resets==1 && reboots==0 && save_count==0);
    puts("PASS: valid MD5 with invalid vector is not published");
    initialise(300);
    json_reply("{\"code\":0,\"msg\":\"succ\",\"data\":{\"target\":\"12345678\",\"tid\":1,\"size\":300,\"md5\":\"00000000000000000000000000000000\",\"status\":1}}",2);
    assert(network_resets==1 && writes==0 && save_count==0);
    initialise(300);
    json_reply("{\"code\":0,\"msg\":\"succ\",\"data\":{\"target\":\"2\",\"tid\":1,\"size\":4294967296,\"md5\":\"00000000000000000000000000000000\",\"status\":1}}",3);
    assert(network_resets==1 && writes==0 && save_count==0);
    puts("PASS: version length and integer overflow rejected");
    initialise(300); {
        uint8_t malformed[]="HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Length: 2\r\n\r\n{}";
        stream(malformed,sizeof(malformed)-1,1);
        assert(network_resets==1 && writes==0 && save_count==0);
    }
    initialise(300); {
        uint8_t malformed[]="HTTP/1.1 200 OK\r\nContent-Length: 2\r\nContent-Length: 2\r\n\r\n{}";
        stream(malformed,sizeof(malformed)-1,1);
        assert(network_resets==1 && writes==0 && save_count==0);
    }
    puts("PASS: chunked and duplicate length rejected");
    {
        uint32_t sizes[]={65536,65537,131077,OTA_APP_CAPACITY};
        for(unsigned j=0;j<4;j++){
            uint32_t len=sizes[j]; memset(external,0x5a,sizeof(external));
            initialise(len); task(len,0,17);
            for(uint32_t off=0;off<len;off+=256){
                uint32_t end=(off+256<=len)?off+255:len-1;
                assert(request_start==off && request_end==end);
                for(uint32_t i=off;i<=end;i++)assert(external[i]==255);
                range_reply(off,end,len,37);
            }
            assert(reboots==1 && save_count==1 && total_write==len);
            assert(!memcmp(external,firmware,len) && external[OTA_BACKUP_BASE]==0x5a);
        }
        initialise(OTA_APP_CAPACITY+1); task(OTA_APP_CAPACITY+1,0,64);
        assert(network_resets==1 && writes==0 && save_count==0);
        puts("PASS: 64 KiB edge, multi-block, 240 KiB ceiling and too-large image");
    }
    return 0;
}
