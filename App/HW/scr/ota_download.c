/* 分片下载固件并校验 */
#include "gd32f30x.h"
#include "main.h"
#include "wifi.h"
#include "mqtt.h"
#include "systick.h"
#include "w25qxx.h"
#include "utils_md5.h"
#include "ota_download.h"
#include <string.h>
#include <stdio.h>

#define HEADER_LIMIT 768U
#define BODY_LIMIT   512U
#define REQUEST_LIMIT_MS 30000UL
#define PROGRESS_LIMIT_MS 10000UL
extern OTA_CB ota;
OTA_Record ota_record;
static struct {
    char header[HEADER_LIMIT+1];
    uint8_t body[BODY_LIMIT+1];
    uint16_t header_used, body_used, body_size, status;
    uint8_t phase, active, header_done;
    uint32_t started, progress, range_start, range_end;
} rx;
static OTA_Image image;
static iot_md5_context digest;
static uint8_t expected_md5[16];
static uint32_t received, image_crc;

static void finish_network(uint32_t error)
{
    rx.active=0;
    rx.header_used=rx.body_used=0;
    Event_Flag &= ~(CONNECT_OTA | CONNECT_WIFI | CONNECT_MQTT |
                   CONNECT_PING | MQTT_SUB | OTA_EVENT);

    if (error) u1_printf("OTA stopped: %lu\r\n", (unsigned long)error);
    WiFi_Reset();
}

void OTA_HTTPRequestBegin(unsigned char phase)
{
    rx.phase=phase;
    rx.active=1;
    rx.header_done=0;
    rx.header_used=rx.body_used=rx.body_size=rx.status=0;
    rx.started=rx.progress=HAL_GetTick();
}

void OTA_DownloadPoll(void)
{
    uint32_t now=HAL_GetTick();
    if (rx.active && ((uint32_t)(now-rx.started)>=REQUEST_LIMIT_MS ||
        (rx.phase!=OTA_HTTP_CONNECT &&
         (uint32_t)(now-rx.progress)>=PROGRESS_LIMIT_MS))) finish_network(1);
}

static const char *white(const char *p)
{
    while (*p==' ' || *p=='\t' || *p=='\r' || *p=='\n') p++;
    return p;
}

static int number(const char **cursor, uint32_t *value)
{
    const char *p=*cursor;
    uint32_t n=0, digit;
    if (*p<'0' || *p>'9') return 0;
    do {
        digit=(uint32_t)(*p-'0');
        if (n>429496729UL || (n==429496729UL && digit>5)) return 0;
        n=n*10+digit; p++;
    } while (*p>='0' && *p<='9');
    *value=n; *cursor=p;
    return 1;
}

static int name_is(const char *p, uint16_t length, const char *name)
{
    uint16_t i;
    char c;
    if (strlen(name)!=length) return 0;
    for (i=0; i<length; i++) {
        c=p[i]; if(c>='A' && c<='Z') c=(char)(c+('a'-'A'));
        if (c!=name[i]) return 0;
    }
    return 1;
}

static int parse_header(void)
{
    char *line, *end, *colon;
    const char *p;
    uint32_t length=0, first=0, last=0, total=0;
    uint8_t have_length=0, have_range=0;
    if (rx.header_used<12 ||
        (memcmp(rx.header,"HTTP/1.1 ",9) && memcmp(rx.header,"HTTP/1.0 ",9)) ||
        rx.header[9]<'0' || rx.header[9]>'9' ||
        rx.header[10]<'0' || rx.header[10]>'9' ||
        rx.header[11]<'0' || rx.header[11]>'9' || rx.header[12]!=' ') return 0;
    rx.status=(uint16_t)((rx.header[9]-'0')*100+
                        (rx.header[10]-'0')*10+rx.header[11]-'0');
    end=strstr(rx.header,"\r\n");
    if (!end) return 0;
    line=end+2;
    while (*line && *line!='\r') {
        end=strstr(line,"\r\n");
        if (!end) return 0;
        *end=0;
        colon=strchr(line,':');
        if (!colon) return 0;
        p=white(colon+1);
        if (name_is(line,(uint16_t)(colon-line),"content-length")) {
            if(have_length || !number(&p,&length) || *white(p)) return 0;
            have_length=1;
        } else if (name_is(line,(uint16_t)(colon-line),"content-range")) {
            if(have_range || strncmp(p,"bytes ",6)) return 0;
            p+=6;
            if(!number(&p,&first) || *p++!='-' || !number(&p,&last) ||
               *p++!='/' || !number(&p,&total) || *white(p)) return 0;
            have_range=1;
        } else if (name_is(line,(uint16_t)(colon-line),"transfer-encoding")) {

            return 0;
        } else if (name_is(line,(uint16_t)(colon-line),"content-encoding") &&
                   strcmp(p,"identity")) return 0;
        line=end+2;
    }
    if(!have_length || length>BODY_LIMIT) return 0;
    if(rx.phase==OTA_HTTP_IMAGE) {
        if(rx.status!=206 || !have_range || first!=rx.range_start ||
           last!=rx.range_end || total!=image.length || last<first ||
           last>=total || length!=last-first+1 || length>256) return 0;
    } else if(rx.status!=200 || length==0) return 0;
    rx.body_size=(uint16_t)length;
    return 1;
}

static const char *field(const char *json, const char *key)
{
    const char *p=json, *start, *end, *value=0;
    uint16_t key_length=(uint16_t)strlen(key);
    while (*p) {
        if (*p++!='"') continue;
        start=p;
        while (*p && *p!='"') {
            if (*p=='\\') { p++; if(!*p) return 0; }
            p++;
        }
        if (!*p) return 0;
        end=p; p=white(p+1);
        if(*p==':' && (uint16_t)(end-start)==key_length &&
           !memcmp(start,key,key_length)) {
            if(value) return 0;
            value=white(p+1);
        }
    }
    return value;
}

static int json_number(const char *key, uint32_t *value)
{
    const char *p=field((char *)rx.body,key);
    if (!p || !number(&p,value)) return 0;
    p=white(p);
    return *p==',' || *p=='}' || *p==']';
}

static int json_string(const char *key, char *out, uint16_t capacity)
{
    const char *p=field((char *)rx.body,key);
    uint16_t n=0;
    if(!p || *p++!='"') return 0;
    while(*p && *p!='"') {
        if(n+1>=capacity || (unsigned char)*p<32 || *p=='\\') return 0;
        out[n++]=*p++;
    }
    if(*p!='"') return 0;
    p=white(p+1);
    if(*p!=',' && *p!='}' && *p!=']') return 0;
    out[n]=0;
    return 1;
}

static int hex_digit(char c)
{
    if(c>='0' && c<='9') return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    if(c>='A' && c<='F') return c-'A'+10;
    return -1;
}

static int task_start(void)
{
    char md5[33];
    uint32_t tid, size, status;
    uint16_t i;
    int a,b;
    memset(&image,0,sizeof(image));
    if(!json_number("tid",&tid) || tid==0 || tid>0x7FFFFFFFUL ||
       !json_number("size",&size) || size<8 || size>OTA_APP_CAPACITY ||
       !json_number("status",&status) || status!=1 ||
       !json_string("target",(char *)image.version,sizeof(image.version)) ||
       !image.version[0] || !json_string("md5",md5,sizeof(md5)) ||
       strlen(md5)!=32 || !OTA_Load(&ota_record) || ota_record.state!=OTA_IDLE)
        return 0;

    for(i=0; image.version[i]; i++) {
        a=image.version[i];
        if(!((a>='0' && a<='9') || (a>='a' && a<='z') ||
             (a>='A' && a<='Z') || a=='.' || a=='_' || a=='-')) return 0;
    }
    for(i=0; i<16; i++) {
        a=hex_digit(md5[i*2]); b=hex_digit(md5[i*2+1]);
        if(a<0 || b<0) return 0;
        expected_md5[i]=(uint8_t)((a<<4)|b);
    }
    if ((ota_record.last_error &&
         !memcmp(image.version,ota_record.candidate.version,sizeof(image.version))) ||
        !memcmp(image.version,ota_record.active.version,sizeof(image.version))) return 0;
    if(!W25Qxx_IsReady()) return 0;
    image.length=size;
    ota.tid=(int)tid;
    ota.ota_num=(int)((size+255)/256);
    ota.ota_last=(int)(size%256); if(!ota.ota_last) ota.ota_last=256;
    ota.ota_counter=1;
    received=0; image_crc=0xFFFFFFFFUL;
    utils_md5_init(&digest); utils_md5_starts(&digest);
    for (i=0; (uint32_t)i*65536UL<size; ++i) {
        W25Qxx_Erase_Block((uint8_t)((OTA_DOWNLOAD_BASE>>16)+i));
        if (!W25Qxx_IsReady()) return 0;
        OTA_WatchdogFeed();
    }
    OTA_WatchdogFeed();
    if(!W25Qxx_IsReady()) return 0;
    WiFi_OTADownload(0,(uint16_t)((size<256?size:256)-1));
    return 1;
}

void WiFi_OTADownload(uint32_t start, uint32_t end)
{
    char request[384];
    int length;
    if(start!=received || start>end || end>=image.length ||
       (uint32_t)end-start+1>256) { finish_network(2); return; }
    rx.range_start=start; rx.range_end=end;
    OTA_HTTPRequestBegin(OTA_HTTP_IMAGE);
    length=snprintf(request,sizeof(request),
        "GET /fuse-ota/%s/%s/%d/download HTTP/1.1\r\n"
        "Authorization:%s\r\nHost: iot-api.heclouds.com\r\n"
        "Accept-Encoding: identity\r\nRange: bytes=%u-%u\r\n\r\n",
        PRODUCTID,DEVICENAME,ota.tid,token.PassWardOTA,(unsigned int)start,(unsigned int)end);
    if(length<=0 || length>=(int)sizeof(request)) { finish_network(2); return; }
    u2_TxDataBuf((uint8_t *)request,(uint32_t)length);
}

static void image_response(void)
{
    uint8_t md5[16];
    uint32_t end;
    if(rx.range_start!=received) { finish_network(3); return; }
    W25Qxx_Write_Data(rx.body,OTA_DOWNLOAD_BASE+received,rx.body_size);
    if(!W25Qxx_IsReady()) { finish_network(4); return; }

    W25Qxx_Read(rx.body+256,OTA_DOWNLOAD_BASE+received,rx.body_size);
    if(!W25Qxx_IsReady() || memcmp(rx.body,rx.body+256,rx.body_size)) {
        finish_network(4); return;
    }
    utils_md5_update(&digest,rx.body,rx.body_size);
    image_crc=OTA_CRC32(image_crc,rx.body,rx.body_size);
    received+=rx.body_size;
    OTA_WatchdogFeed();
    if(received<image.length) {
        ota.ota_counter++;
        end=received+255; if(end>=image.length) end=image.length-1;
        WiFi_OTADownload(received,end);
        return;
    }
    utils_md5_finish(&digest,md5);
    image.crc32=image_crc ^ 0xFFFFFFFFUL;
    W25Qxx_Read(rx.body,OTA_DOWNLOAD_BASE,8);
    if(memcmp(md5,expected_md5,sizeof(md5)) || !W25Qxx_IsReady() ||
       !OTA_VectorValid(rx.body,image.length) ||
       OTA_ExternalCRC(OTA_DOWNLOAD_BASE,image.length)!=image.crc32 ||
       !W25Qxx_IsReady()) { finish_network(5); return; }

    ota_record.candidate=image;
    ota_record.state=OTA_READY;
    ota_record.attempts=0;
    ota_record.last_error=0;
    if(!OTA_Save(&ota_record)) { finish_network(6); return; }
    rx.active=0;
    u1_printf("OTA verified, rebooting\r\n");
    OTA_WatchdogFeed();
    NVIC_SystemReset();
}

static void response(void)
{
    uint32_t code;
    char message[16];
    if(rx.phase==OTA_HTTP_IMAGE) { image_response(); return; }
    rx.body[rx.body_size]=0;
    if(strlen((char *)rx.body)!=rx.body_size ||
       *white((char *)rx.body)!='{' ||
       !json_string("msg",message,sizeof(message))) { finish_network(7); return; }
    if(rx.phase==OTA_HTTP_CHECK && !strcmp(message,"not exist")) {
        finish_network(0); return;
    }
    if(!json_number("code",&code) || code || strcmp(message,"succ")) {
        finish_network(7); return;
    }
    if(rx.phase==OTA_HTTP_VERSION) {

        OTA_HTTPRequestBegin(OTA_HTTP_CHECK);
        WiFi_CheckOTATask();
    } else if(rx.phase==OTA_HTTP_CHECK) {
        if(!task_start()) finish_network(8);
    } else finish_network(7);
}

void OTAServer_ProcessData(uint8_t *data, uint16_t length)
{
    uint16_t i;
    if(!rx.active || rx.phase==OTA_HTTP_CONNECT || !length) return;
    for(i=0; i<length; i++) {
        rx.progress=HAL_GetTick();
        if(!rx.header_done) {
            if(!data[i] || rx.header_used>=HEADER_LIMIT) { finish_network(9); return; }
            rx.header[rx.header_used++]=(char)data[i];
            rx.header[rx.header_used]=0;
            if(rx.header_used>=4 &&
               !memcmp(rx.header+rx.header_used-4,"\r\n\r\n",4)) {
                if(!parse_header()) { finish_network(9); return; }
                rx.header_done=1;
            }
        } else {
            if(rx.body_used>=rx.body_size) { finish_network(9); return; }
            rx.body[rx.body_used++]=data[i];
        }
        if(rx.header_done && rx.body_used==rx.body_size) {

            if(i+1!=length) { finish_network(9); return; }
            response(); return;
        }
    }
}
