/* ESP8266 联网和云端通信 */
#ifndef WIFI_DEBUG
#define WIFI_TRACE(...) ((void)0)
#else
#define WIFI_TRACE(...) u1_printf(__VA_ARGS__)
#endif

#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "usart.h"
#include "wifi.h"
#include "app_os.h"
#include "mqtt.h"
#include "relay.h"
#include "ws2812b.h"
#include "eeprom.h"
#include "timer.h"
#include "buzzer.h"
#include "w25qxx.h"
#include "adc.h"
#include "ota_download.h"

OTA_CB  ota;

void WiFi_Reset(void)

{

	WIFI_RESET(0);
    SerialFlushNetwork();

	HAL_Delay(500);

	WIFI_RESET(1);

	HAL_Delay(500);

}

void WiFi_ProcessData(uint8_t *data, uint16_t data_len)

{

	if(strstr((char *)data,"ERROR")){

		WIFI_TRACE("WiFi模块出错，重启\r\n");

		Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

	}

	if(strstr((char *)data,"AT+CWMODE=1\r\r\n")){

		WIFI_TRACE("WiFi模块设置STA模式成功\r\n");

		u2_printf("AT+CWSTARTSMART\r\n");

	}

	if(strstr((char *)data,"AT+CWSTARTSMART\r\r\n")){

		WIFI_TRACE("请对WiFi模块配网\r\n");

		u2_printf("AT+CWAUTOCONN=1\r\n");

	}

	if(strstr((char *)data,"WIFI GOT IP\r\n")){

		WIFI_TRACE("wifi模块连接上路由器\r\n");

		u2_printf("AT+CIPMUX=0\r\n");

	}

	if(strstr((char *)data,"AT+CIPMUX=0\r\r\n")){

		WIFI_TRACE("WiFi模块关闭多路连接成功\r\n");

		u2_printf("AT+CIPMODE=1\r\n");

	}

	if(strstr((char *)data,"AT+CIPMODE=1\r\r\n")){

		WIFI_TRACE("WiFi模块透传模式成功，等待连接服务器\r\n");

		if(Event_Flag&OTA_EVENT){

			WIFI_TRACE("连接OTA服务器\r\n");

			u2_printf("AT+CIPSTART=\"TCP\",\"%s\",%d\r\n",OTA_SERVER,OTA_PORT);

		}else{

			WIFI_TRACE("连接MQTT服务器\r\n");

			u2_printf("AT+CIPSTART=\"TCP\",\"%s\",%d\r\n",MQTT_SERVER,MQTT_PORT);

		}

	}

	if(strstr((char *)data,"CONNECT\r\n\r\nOK\r\n")){

		WIFI_TRACE("WiFi模块连接上服务器\r\n");

		u2_printf("AT+CIPSEND\r\n");

	}

	if(strstr((char *)data,"\r\nOK\r\n\r\n>")){

		WIFI_TRACE("WiFi模块进入透传成功\r\n");

		if(Event_Flag&OTA_EVENT){

			Event_Flag |= CONNECT_OTA;

			Event_Flag |= CONNECT_WIFI;

			WiFi_PropertyVersion();

		}else{

			WIFI_TRACE("准备发送1号CONNECT报文\r\n");

			soft_timer.Ping_TimerCounter = HAL_GetTick();

			soft_timer.OLED_TimerCounter = HAL_GetTick();

			soft_timer.MQ4_TimerCounter = HAL_GetTick();

			Event_Flag |= CONNECT_MQTT;

			Event_Flag |= CONNECT_WIFI;

			MQTT_Connect(60);

			u2_TxDataBuf(mqtt.buff,mqtt.lenth);

		}

	}

}

void Server_ProcessData(uint8_t *data, uint16_t data_len)

{

	int8_t res,i;

	unsigned char qs;

	unsigned int messageid;

	char postdata[256];

	res = MQTT_CONNACK(data,data_len);

	if(res != -1){

		WIFI_TRACE("接收到CONNACK报文\r\n");

		switch(res){

			case 0x00 : WIFI_TRACE("CONNECT报文成功\r\n");

						for(i=0;i<TopicNum;i++){

							MQTT_SUBSCRIBE(TopicBuff[i],0);

							u2_TxDataBuf(mqtt.buff,mqtt.lenth);

						}

						break;

			case 0x01 : WIFI_TRACE("连接已拒绝，不支持的协议版本，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

			case 0x02 : WIFI_TRACE("连接已拒绝，不合格的客户端标识符，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

			case 0x03 : WIFI_TRACE("连接已拒绝，服务端不可用，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

			case 0x04 : WIFI_TRACE("连接已拒绝，无效的用户名或密码，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

			case 0x05 : WIFI_TRACE("连接已拒绝，未授权，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

			default   : WIFI_TRACE("连接已拒绝，未知状态，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

		}

	}

	res = MQTT_PINGRESP(data,data_len);

	if(res != -1){

		WIFI_TRACE("接收到PINGRESP报文\r\n");

		Event_Flag &=~ CONNECT_PING;

	}

	res = MQTT_SUBACK(data,data_len);

	if(res != -1){

		WIFI_TRACE("接收到SUBACK报文\r\n");

		switch(res){

			case 0x00 :

			case 0x01 :

			case 0x02 : WIFI_TRACE("订阅Topic成功\r\n");

						WiFi_SyncState();

						Event_Flag |= MQTT_SUB;

						break;

			default   : WIFI_TRACE("订阅Topic失败，准备重启\r\n");

						Event_Flag &= ~(CONNECT_WIFI|CONNECT_OTA|CONNECT_MQTT|CONNECT_PING|MQTT_SUB|OTA_EVENT); WiFi_Reset(); return;

		}

	}

	res = MQTT_ProcessPUBLISH(data,data_len,&qs,&messageid);

	if(res != -1){

		if(qs == 0){

			WIFI_TRACE("接收到服务器推送的等级0的Publsh报文Topic：%s\r\n",&mqtt.topic[2]);

			WIFI_TRACE("接收到服务器推送的等级0的Publsh报文Data：%s\r\n",&mqtt.data[2]);

			if(strstr((char *)&mqtt.data[2],"\"Lock_Switch\":true")){

				WIFI_TRACE("打开电磁锁\r\n");

				App_OpenLock();

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Lock_Switch\":{\"value\":true}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Curtain_Switch\":true")){

				WIFI_TRACE("打开窗帘，步进电机顺时针转动1圈\r\n");

				TIM3_MotorPWM(0,1);

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Curtain_Switch\":{\"value\":true}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Curtain_Switch\":false")){

				WIFI_TRACE("关闭窗帘，步进电机逆时针转动1圈\r\n");

				TIM3_MotorPWM(1,1);

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Curtain_Switch\":{\"value\":false}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Body_Switch\":true")){

				WIFI_TRACE("打开人体雷达探测\r\n");

				info.Body_Switch = 1;

				soft_timer.Radar_TimerCounter = HAL_GetTick();

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Body_Switch\":{\"value\":true}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Body_Switch\":false")){

				WIFI_TRACE("关闭人体雷达探测\r\n");

				info.Body_Switch = 0;

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Body_Switch\":{\"value\":false}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Pump_Switch\":true")){

				WIFI_TRACE("打开水泵自动灌溉\r\n");

				info.Pump_Switch = 1;

				App_SetPump(1);				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\": \"%d\",\"params\":{\"Pump_Switch\":{\"value\":true}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Pump_Switch\":false")){

				WIFI_TRACE("关闭水泵自动灌溉\r\n");

				info.Pump_Switch = 0;

				App_SetPump(0);				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\": \"%d\",\"params\":{\"Pump_Switch\":{\"value\":false}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"ElecLock_Switch\":true")){

				info.ElecLock_Switch = 1;

				WIFI_TRACE("打开电磁锁\r\n");

			}

			if(strstr((char *)&mqtt.data[2],"\"ElecLock_Switch\":false")){

				info.ElecLock_Switch = 0;

				WIFI_TRACE("关闭电磁锁\r\n");

			}

			if(strstr((char *)&mqtt.data[2],"\"GreenHouse_Switch\":true")){

				info.GreenHouse_Switch = 1;

				WIFI_TRACE("打开温室大棚\r\n");

			}

			if(strstr((char *)&mqtt.data[2],"\"GreenHouse_Switch\":false")){

				info.GreenHouse_Switch = 0;

				WIFI_TRACE("关闭温室大棚\r\n");

			}

			if(strstr((char *)&mqtt.data[2],"\"Colour_Power\":true")){

				WIFI_TRACE("打开彩灯\r\n");

				info.Colour_Power = 1;

				WS2812B_SetData(clour_databuff[info.Colour_Data],info.Colour_Bright,4);

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Colour_Power\":{\"value\":true}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Colour_Power\":false")){

				WIFI_TRACE("关闭彩灯\r\n");

				info.Colour_Power = 0;

				WS2812B_Close(4);

				memset(postdata,0,256);

				sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Colour_Power\":{\"value\":false}}}",++Message_ID);

				WiFi_PropertyPost(postdata);

			}

			if(strstr((char *)&mqtt.data[2],"\"Colour_Data\"")){

				if(sscanf((char *)&mqtt.data[2],"{\"id\":\"%*d\",\"version\":\"1.0\",\"params\":{\"Colour_Data\":%d}}",&info.Colour_Data)==1){

					WIFI_TRACE("颜色：%d\r\n",info.Colour_Data);

					if(info.Colour_Power == 1){

						WS2812B_SetData(clour_databuff[info.Colour_Data],info.Colour_Bright,4);

					}

					memset(postdata,0,256);

					sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Colour_Data\":{\"value\":%d}}}",++Message_ID,info.Colour_Data);

					WiFi_PropertyPost(postdata);

				}

			}

			if(strstr((char *)&mqtt.data[2],"\"Colour_Bright\"")){

				if(sscanf((char *)&mqtt.data[2],"{\"id\":\"%*d\",\"version\":\"1.0\",\"params\":{\"Colour_Bright\":%d}}",&info.Colour_Bright)==1){

					WIFI_TRACE("亮度：%d\r\n",info.Colour_Bright);

					if(info.Colour_Power == 1){

						WS2812B_SetData(clour_databuff[info.Colour_Data],info.Colour_Bright,4);

					}

					memset(postdata,0,256);

					sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Colour_Bright\":{\"value\":%d}}}",++Message_ID,info.Colour_Bright);

					WiFi_PropertyPost(postdata);

				}

			}

			if(strstr((char *)&mqtt.data[2],"\"Soil_HighThreshold\"")){

				if(sscanf((char *)&mqtt.data[2],"{\"id\":\"%*d\",\"version\":\"1.0\",\"params\":{\"Soil_HighThreshold\":%d}}",&info.Soil_HighThreshold)==1){

					WIFI_TRACE("土壤湿度模块 ADC上限值：%d\r\n",info.Soil_HighThreshold);

					App_SetLimits(info.Soil_LowThreshold, info.Soil_HighThreshold);

					memset(postdata,0,256);

					sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Soil_HighThreshold\":{\"value\":%d}}}",++Message_ID,info.Soil_HighThreshold);

					WiFi_PropertyPost(postdata);

				}

			}

			if(strstr((char *)&mqtt.data[2],"\"Soil_LowThreshold\"")){

				if(sscanf((char *)&mqtt.data[2],"{\"id\":\"%*d\",\"version\":\"1.0\",\"params\":{\"Soil_LowThreshold\":%d}}",&info.Soil_LowThreshold)==1){

					WIFI_TRACE("土壤湿度模块 ADC下限值：%d\r\n",info.Soil_LowThreshold);

					App_SetLimits(info.Soil_LowThreshold, info.Soil_HighThreshold);

					memset(postdata,0,256);

					sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Soil_LowThreshold\":{\"value\":%d}}}",++Message_ID,info.Soil_LowThreshold);

					WiFi_PropertyPost(postdata);

				}

			}

			EEprom_WriteData(0,&info,INFO_STRUCT_LEN);

		}

	}

}

void WiFi_PropertyPost(char *postdata)

{

	char posttopic[64];

	memset(posttopic,0,64);

	sprintf(posttopic,"$sys/%s/%s/thing/property/post",PRODUCTID,DEVICENAME);

	MQTT_PUBLISH0(0,posttopic,(unsigned char *)postdata,strlen((char *)postdata));

	u2_TxDataBuf(mqtt.buff,mqtt.lenth);

}

void WiFi_EventPost(char *postevent)

{

	char posttopic[64];

	memset(posttopic,0,64);

	sprintf(posttopic,"$sys/%s/%s/thing/event/post",PRODUCTID,DEVICENAME);

	MQTT_PUBLISH0(0,posttopic,(unsigned char *)postevent,strlen((char *)postevent));

	u2_TxDataBuf(mqtt.buff,mqtt.lenth);

}

void WiFi_SyncState(void)

{

	char posttopic[64],postdata[256];

	char temp[4][10];

	if(info.Body_Switch == 1)

		sprintf(&temp[0][0],"true");

	else

		sprintf(&temp[0][0],"false");

	if(info.Curtain_Switch == 1)

		sprintf(&temp[1][0],"true");

	else

		sprintf(&temp[1][0],"false");

	if(info.Colour_Power == 1)

		sprintf(&temp[2][0],"true");

	else

		sprintf(&temp[2][0],"false");

		if(info.Pump_Switch == 1)

			sprintf(&temp[3][0],"true");

		else

			sprintf(&temp[3][0],"false");

	memset(posttopic,0,64);

	sprintf(posttopic,"$sys/%s/%s/thing/property/post",PRODUCTID,DEVICENAME);

	memset(postdata,0,256);

	sprintf((char *)postdata,"{\"id\":\"%d\",\"params\":{\"Body_Switch\":{\"value\":%s},\"Curtain_Switch\":{\"value\":%s},\"Colour_Power\":{\"value\":%s},\"Pump_Switch\":{\"value\":%s},\"Colour_Data\":{\"value\":%d},\"Colour_Bright\":{\"value\":%d},\"WarningData\":{\"value\":0}}}",++Message_ID,&temp[0][0],&temp[1][0],&temp[2][0],&temp[3][0],info.Colour_Data,info.Colour_Bright);

	MQTT_PUBLISH0(0,posttopic,(unsigned char *)postdata,strlen((char *)postdata));

	u2_TxDataBuf(mqtt.buff,mqtt.lenth);

}

void WiFi_ActiveEvent(void)

{
    OTA_DownloadPoll();

	if((Event_Flag&CONNECT_MQTT)&&(HAL_GetTick() - soft_timer.Ping_TimerCounter >=30000)){

			soft_timer.Ping_TimerCounter = HAL_GetTick();

			MQTT_PINGREQ();

			u2_TxDataBuf(mqtt.buff,mqtt.lenth);

		}

	if(Event_Flag&WIFI_AIRKISS){

		Event_Flag &=~ WIFI_AIRKISS;

		WIFI_TRACE("准备WiFi配网\r\n");

		if(Event_Flag&CONNECT_WIFI){

			Event_Flag &=~ CONNECT_OTA;

			Event_Flag &=~ CONNECT_MQTT;

			Event_Flag &=~ CONNECT_WIFI;

 			Event_Flag &=~ CONNECT_PING;

 			Event_Flag &=~ MQTT_SUB;

		}

		WiFi_Reset();

		u2_printf("AT+CWMODE=1\r\n");

	}

}

void WiFi_PropertyVersion(void)

{

	char versionatabuff[128];
    char tempdatabuff[384];
    OTA_HTTPRequestBegin(1);

	memset(versionatabuff,0,128);

	memset(tempdatabuff,0,384);

	sprintf(versionatabuff,"{\"s_version\":\"%s\",\"f_version\": \"null\"}",info.Version);

	sprintf(tempdatabuff,"POST /fuse-ota/%s/%s/version HTTP/1.1\r\nContent-Type: application/json\r\nAuthorization:%s\r\nhost:iot-api.heclouds.com\r\nContent-Length:%d\r\n\r\n%s",PRODUCTID,DEVICENAME,token.PassWardOTA,strlen(versionatabuff),versionatabuff);

	u2_TxDataBuf((uint8_t *)tempdatabuff,strlen(tempdatabuff));

}

void WiFi_CheckOTATask(void)

{

	char tempdatabuff[384];
    OTA_HTTPRequestBegin(2);

	memset(tempdatabuff,0,384);

	sprintf(tempdatabuff,"GET /fuse-ota/%s/%s/check?type=2&version=%s HTTP/1.1\r\nContent-Type: application/json\r\nAuthorization:%s\r\nhost:iot-api.heclouds.com\r\n\r\n",PRODUCTID,DEVICENAME,info.Version,token.PassWardOTA);

	u2_TxDataBuf((uint8_t *)tempdatabuff,strlen(tempdatabuff));

}
