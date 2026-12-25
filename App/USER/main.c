/* 设备初始化和任务调度 */
#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "led.h"
#include "ws2812b.h"
#include "buzzer.h"
#include "relay.h"
#include "usart.h"
#include "dht11.h"
#include "mq4.h"
#include "radar.h"
#include "timer.h"
#include "spi.h"
#include "w25qxx.h"
#include "i2c.h"
#include "eeprom.h"
#include "bh1750.h"
#include "oled.h"
#include "adc.h"
#include "finger.h"
#include "wifi.h"
#include "mqtt.h"
#include "ota_app.h"
#include "ota_download.h"
#include <string.h>

static uint8_t OTA_IsRollbackCommand(const uint8_t *data, uint16_t length)
{
    while(length && (data[length-1U]=='\r' || data[length-1U]=='\n')) --length;
    return length==12U && memcmp(data,"OTA ROLLBACK",12U)==0;
}

uint32_t  Event_Flag;

uint32_t  Temp_EventFlag;

Info_CB   info;

uint32_t  Message_ID;

uint8_t   OLED_Page = 0;

#define   OLED_PAGE_MAX   4

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "event_groups.h"
#include "app_os.h"
#define READY_BIT 1U
#define CONFIRM_ALLOWED 2U
#define NET_OK 4U
#define CONTROL_OK 8U
#define SENSOR_OK 16U
#define SOIL_OK 32U
#define REQUIRED (NET_OK|CONTROL_OK|SENSOR_OK|SOIL_OK)
#define SOIL_MODE 1U
#define SOIL_VALUE 2U
#define LOCK_OPEN 4U
#define RADAR_ALARM 8U
#define PUMP_RUNNING 16U
#define ALARM_REQUEST 32U

typedef struct { double temp, humi, light; uint8_t valid; } Sample;
typedef struct { Info_CB data; uint32_t soil; uint8_t page,water,fire,gas,radar,pump; } Frame;
static QueueHandle_t sample_box, frame_box, soil_box, soil_report;
static SemaphoreHandle_t bus;
static TaskHandle_t network_handle,control_handle;
static EventGroupHandle_t health;
static volatile uint32_t last_net,last_control,last_sensor,last_adc;
static volatile uint32_t pump_auto, limits, radar_on, lock_expired;
static uint8_t serial_data[1025];
volatile uint8_t supervisor_online;
volatile uint32_t fault_reason;
void SystemFault(unsigned long why){
    fault_reason=why;__disable_irq();
    gpio_bit_set(GPIOA,GPIO_PIN_11|GPIO_PIN_12);NVIC_SystemReset();for(;;){}
}
void vApplicationMallocFailedHook(void){SystemFault(0xA001);}
void vApplicationStackOverflowHook(TaskHandle_t t,char *name){(void)t;(void)name;SystemFault(0xA002);}
void BusTake(void){

    if(xSemaphoreGetMutexHolder(bus)!=xTaskGetCurrentTaskHandle())
        configASSERT(xSemaphoreTake(bus,pdMS_TO_TICKS(500))==pdTRUE);
}
void BusGive(void){configASSERT(xSemaphoreGive(bus)==pdTRUE);}
void SerialWakeFromISR(void){
    BaseType_t wake=pdFALSE;
    xTaskNotifyFromISR(network_handle,0x100U,eSetBits,&wake);portYIELD_FROM_ISR(wake);
}
void InputEdgeFromISR(uint32_t edges){
    BaseType_t wake=pdFALSE;
    xTaskNotifyFromISR(network_handle,edges,eSetBits,&wake);
    if(edges&INPUT_ALARM)xTaskNotifyFromISR(control_handle,ALARM_REQUEST,eSetBits,&wake);
    portYIELD_FROM_ISR(wake);
}
void SoilFromISR(uint16_t raw){
    BaseType_t wake=pdFALSE;
    xQueueOverwriteFromISR(soil_box,&raw,&wake);
    xTaskNotifyFromISR(control_handle,SOIL_VALUE,eSetBits,&wake);portYIELD_FROM_ISR(wake);
}
void App_SetLimits(uint32_t low,uint32_t high){
    if(low>=high || high>4095){low=limits&0xffff;high=limits>>16;}
    if(!high){low=1500;high=3000;}
    info.Soil_LowThreshold=low;info.Soil_HighThreshold=high;
    limits=(high<<16)|low;
    adc_watchdog_threshold_config(ADC0,(uint16_t)low,(uint16_t)high);
}
void App_SetPump(uint32_t enabled){
    pump_auto=!!enabled;xTaskNotify(control_handle,SOIL_MODE,eSetBits);
}
void App_OpenLock(void){xTaskNotify(control_handle,LOCK_OPEN,eSetBits);}
static void wait_ready(void){xEventGroupWaitBits(health,READY_BIT,pdFALSE,pdTRUE,portMAX_DELAY);}
static void Control(void *arg){
    uint32_t bits,now,lock_at=0,alarm_at=0;uint16_t soil=0;int valid=0;
    (void)arg;wait_ready();
    for(;;){
        bits=0;xTaskNotifyWait(0,~0UL,&bits,pdMS_TO_TICKS(50));now=HAL_GetTick();
        if(bits&LOCK_OPEN){RELAY1_ON;lock_at=now;}
        if(!RELAY1_STA && now-lock_at>=3000U){RELAY1_OFF;lock_expired=1;}
        if(xQueueReceive(soil_box,&soil,0)==pdTRUE){
            last_adc=now;valid=1;xQueueOverwrite(soil_report,&soil);
            xEventGroupSetBits(health,SOIL_OK);
        }
        if(!pump_auto || !valid || now-last_adc>12000U || soil<=(limits&0xffffU)) {RELAY2_OFF;}
        else if(soil>=(limits>>16)){RELAY2_ON;}
        if(!WATER_STA || FIRE_STA || !MQ4_STA || (radar_on && RADAR_STA)){
            BUZZER_ON;alarm_at=now;
        } else if(now-alarm_at>=3000U){BUZZER_OFF;}
        last_control=now;xEventGroupSetBits(health,CONTROL_OK);
    }
}
static void Sensor(void *arg){
    TickType_t next; Sample data={0};(void)arg;wait_ready();next=xTaskGetTickCount();
    for(;;){
        data.light=BH1750_Data();data.valid=DHT11_Data(&data.temp,&data.humi)==0;
        xQueueOverwrite(sample_box,&data);last_sensor=HAL_GetTick();
        xEventGroupSetBits(health,SENSOR_OK);
        vTaskDelayUntil(&next,pdMS_TO_TICKS(5000));
    }
}
static void Display(void *arg){
    Frame frame;(void)arg;wait_ready();
    for(;;){
        if(!xQueueReceive(frame_box,&frame,portMAX_DELAY))continue;
        			OLED_Clear();
			switch(frame.page){
				case 0:
					OLED_ShowString(0, 0, "光照", OLED_8X16);
					OLED_Printf(48, 0, OLED_8X16, ":%.2f", frame.data.Light_Data);
					OLED_ShowString(0, 16, "温度", OLED_8X16);
					OLED_Printf(48, 16, OLED_8X16, ":%.2f", frame.data.Temp_Data);
					OLED_ShowString(0, 32, "湿度", OLED_8X16);
					OLED_Printf(48, 32, OLED_8X16, ":%.2f", frame.data.Humi_Data);
					break;
				case 1:
					OLED_ShowString(0, 0, "人体检测", OLED_8X16);
					OLED_Printf(72, 0, OLED_8X16, ":%s", (frame.data.Body_Switch == 0) ? "关闭" : (frame.radar ? "有人" : "无人"));
					OLED_ShowString(0, 16, "火焰检测", OLED_8X16);
					OLED_Printf(72, 16, OLED_8X16, ":%s", frame.fire ? "报警" : "正常");
					OLED_ShowString(0, 32, "天然气", OLED_8X16);
					OLED_Printf(72, 32, OLED_8X16, ":%s", frame.gas ? "报警" : "正常");
					break;
				case 2:
					OLED_ShowString(0, 0, "水浸检测", OLED_8X16);
					OLED_Printf(72, 0, OLED_8X16, ":%s", frame.water ? "报警" : "正常");
					OLED_ShowString(0, 16, "土壤湿度", OLED_8X16);
					OLED_Printf(72, 16, OLED_8X16, ":%s", (frame.soil >= frame.data.Soil_HighThreshold) ? "干燥" : ((frame.soil <= frame.data.Soil_LowThreshold) ? "湿润" : "正常"));
					OLED_ShowString(0, 32, "水泵", OLED_8X16);
					OLED_Printf(72, 32, OLED_8X16, ":%s", frame.pump ? "开启" : "关闭");
					break;
				case 3:
					OLED_ShowString(0, 0, "电磁锁", OLED_8X16);
					OLED_Printf(72, 0, OLED_8X16, ":%s", frame.data.ElecLock_Switch ? "开启" : "关闭");
					OLED_ShowString(0, 16, "温室大棚", OLED_8X16);
					OLED_Printf(72, 16, OLED_8X16, ":%s", frame.data.GreenHouse_Switch ? "开启" : "关闭");
					OLED_ShowString(0, 32, "指纹ID", OLED_8X16);
					OLED_Printf(72, 32, OLED_8X16, ":%d", frame.data.Finger_ID);
					break;
			}
			OLED_Printf(96, 48, OLED_8X16, "%d/%d", frame.page + 1, OLED_PAGE_MAX);
        BusTake(); OLED_Update(); BusGive();
    }
}
void App_ProcessButton(uint32_t duration){
    if((duration >= 100) && (duration < 400)){
					Event_Flag |= SWITCH_OLED_PAGE;
				}
				if((duration>=10000)&&(duration<15000)&&(!(Event_Flag&FINGER_ADMIN_EXIST))){
				Event_Flag |= FINGER_ADD_ADMIN;
			}else if((duration>=5000)&&(duration<10000)&&(Event_Flag&FINGER_ADMIN_EXIST)){
				Event_Flag |= FINGER_ADD_PRINT;
				Event_Flag |= FINGER_VERIFY_PASSWORD;
				Finger_Num = 0;
			}else if((duration>=20000)&&(Event_Flag&FINGER_ADMIN_EXIST)){
				Event_Flag |= FINGER_CLEAR_PRINT;
				Event_Flag |= FINGER_VERIFY_PASSWORD;
				Finger_Num = 0;
			}else if((duration>=2000)&&(duration<5000)){
					Event_Flag |= WIFI_AIRKISS;
			}
}
static void report_alarm(unsigned code,uint32_t *last,int active){
    char s[192];uint32_t now=HAL_GetTick();
    if(!active || !(Event_Flag&MQTT_SUB) || now-*last<1000)return;
    *last=now;
    snprintf(s,sizeof(s),"{\"id\":\"%lu\",\"version\":\"1.0\",\"params\":{\"Warning\":{\"value\":{\"Warning_Para\":%u}}}}",(unsigned long)++Message_ID,code);
    WiFi_EventPost(s);
    snprintf(s,sizeof(s),"{\"id\":\"%lu\",\"params\":{\"WarningData\":{\"value\":%u}}}",(unsigned long)++Message_ID,code);
    WiFi_PropertyPost(s);
}
static void handle_uart(void){
    uint16_t n;
    n=SerialRead(1,serial_data,sizeof(serial_data));
    if(n){
        if(OTA_IsRollbackCommand(serial_data,n)){
            if((Event_Flag&OTA_EVENT) || !OTA_AppRequestRollback())u1_printf("OTA rollback unavailable\r\n");
        } else U1_FingerEvent(serial_data,n);
    }
    n=SerialRead(2,serial_data,sizeof(serial_data));
    if(n){
        if(!(Event_Flag&CONNECT_WIFI))WiFi_ProcessData(serial_data,n);
        else if(Event_Flag&CONNECT_OTA)OTAServer_ProcessData(serial_data,n);
        else Server_ProcessData(serial_data,n);
    }
    n=SerialRead(3,serial_data,sizeof(serial_data));
    if(n)Finger_PassiveEvent(serial_data,n);
}
static void Protocol(void *arg){
    uint32_t bits,now,screen=0,blink=0,alarms[4]={0};uint16_t raw;
    Sample data; Frame frame;char postdata[256];
    (void)arg;App_InitBoard();U1_Init(115200);DHT11_Init();
    FlashSPI_Init(); W25Qxx_Init(); IIC_Init(); OLED_Init(); EEprom_ReadInfo(); OTA_AppInit();
    info.Pump_Switch=0;info.ElecLock_Switch=0;info.GreenHouse_Switch=0;info.Finger_ID=0;
    Finger_Init();TIM4_CaptureInit();ADC1_Init();App_SetLimits(info.Soil_LowThreshold,info.Soil_HighThreshold);
    TIM2_KeyCaptureInit();U2_Init(115200);MQTT_Init();
    last_net=last_control=last_sensor=last_adc=HAL_GetTick();
    xEventGroupSetBits(health,READY_BIT);
    if(!OTA_AppIsTrial()){Event_Flag|=OTA_EVENT;OTA_HTTPRequestBegin(OTA_HTTP_CONNECT);}
    WiFi_Reset();u1_printf("GD32F303CC %lu Hz / RTOS / OTA ready\r\n",(unsigned long)SystemCoreClock);
    for(;;){
        bits=0;xTaskNotifyWait(0,~0UL,&bits,pdMS_TO_TICKS(5));
        if(bits&INPUT_KEY)App_ProcessButton(button_ms);
        if(bits&INPUT_TOUCH){
            if(!Finger_STA)Event_Flag&=~FINGER_TOUCH;
            else if((Event_Flag&FINGER_ALL_EVENT)==FINGER_ADMIN_EXIST)Event_Flag|=FINGER_TOUCH;
        }
        handle_uart();Finger_ActiveEvent();WiFi_ActiveEvent();now=HAL_GetTick();
        if(now-blink>=500U){LED_TOGGLE;blink=now;}
        if(lock_expired){
            lock_expired=0;
            if(Event_Flag&MQTT_SUB){
                snprintf(postdata,sizeof(postdata),"{\"id\":\"%lu\",\"params\":{\"Lock_Switch\":{\"value\":false}}}",(unsigned long)++Message_ID);
                WiFi_PropertyPost(postdata);
            }
        }
        if(xQueueReceive(sample_box,&data,0)==pdTRUE){
            info.Light_Data=data.light;
            if(data.valid){info.Temp_Data=data.temp;info.Humi_Data=data.humi;}
            if(Event_Flag&MQTT_SUB){
                snprintf(postdata,sizeof(postdata),"{\"id\":\"%d\",\"params\":{\"Temp_Data\":{\"value\":%.2f},\"Humi_Data\":{\"value\":%.2f},\"Light_Data\":{\"value\":%.2f}}}",++Message_ID,info.Temp_Data,info.Humi_Data,info.Light_Data);
                WiFi_PropertyPost(postdata);
            }
        }
        if(xQueueReceive(soil_report,&raw,0)==pdTRUE){
            Soil_Moisture_Value=raw;
            if(Event_Flag&MQTT_SUB){
                snprintf(postdata,sizeof(postdata),"{\"id\":\"%lu\",\"params\":{\"Soil_Moisture\":{\"value\":%u}}}",(unsigned long)++Message_ID,(unsigned)raw);
                WiFi_PropertyPost(postdata);
            }
        }
        radar_on=info.Body_Switch;App_SampleInputs();
        report_alarm(1,&alarms[0],Water_Flag);report_alarm(2,&alarms[1],Fire_Flag);
        report_alarm(3,&alarms[2],MQ4_Flag);report_alarm(4,&alarms[3],radar_on && Radar_Flag);
        if(Event_Flag&SWITCH_OLED_PAGE){Event_Flag&=~SWITCH_OLED_PAGE;OLED_Page=(OLED_Page+1)%OLED_PAGE_MAX;screen=now-500U;}
        if(now-screen>=500U){
            frame.data=info;frame.page=OLED_Page;frame.soil=Soil_Moisture_Value;
            frame.radar=Radar_Flag;frame.fire=Fire_Flag;frame.water=Water_Flag;frame.gas=MQ4_Flag;frame.pump=!RELAY2_STA;
            xQueueOverwrite(frame_box,&frame);screen=now;
        }
        last_net=HAL_GetTick();xEventGroupSetBits(health,NET_OK);
        if(xEventGroupGetBits(health)&CONFIRM_ALLOWED) OTA_AppPoll();
    }
}
static void Monitor(void *arg){
    (void)arg;wait_ready();supervisor_online=1;
    for(;;){
        uint32_t now=HAL_GetTick(); EventBits_t seen=xEventGroupGetBits(health);
        if(now-last_control<1500U && now-last_sensor<12000U && now-last_net<15000U && now-last_adc<15000U){
            fwdgt_counter_reload();
            if((seen&REQUIRED)==REQUIRED)xEventGroupSetBits(health,CONFIRM_ALLOWED);
        }else xEventGroupClearBits(health,CONFIRM_ALLOWED);
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
int main(void){
    SCB->VTOR=OTA_APP_BASE;__DSB();__ISB();
    nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);
    SysTick_Init();OTA_WatchdogStart();
    bus=xSemaphoreCreateMutex(); health=xEventGroupCreate();
    soil_box=xQueueCreate(1,sizeof(uint16_t));soil_report=xQueueCreate(1,sizeof(uint16_t));
    frame_box=xQueueCreate(1,sizeof(Frame));sample_box=xQueueCreate(1,sizeof(Sample));
    configASSERT(bus && health && soil_box && soil_report && frame_box && sample_box);
    configASSERT(xTaskCreate(Control,"control",384,NULL,4,&control_handle)==pdPASS);
    configASSERT(xTaskCreate(Monitor,"monitor",320,NULL,5,NULL)==pdPASS);
    configASSERT(xTaskCreate(Sensor,"sensor",448,NULL,2,NULL)==pdPASS);
    configASSERT(xTaskCreate(Display,"display",768,NULL,1,NULL)==pdPASS);
    configASSERT(xTaskCreate(Protocol,"net_ota",1664,NULL,3,&network_handle)==pdPASS);
    vTaskStartScheduler();SystemFault(0xA003);return 0;
}
