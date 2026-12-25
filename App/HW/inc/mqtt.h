#ifndef  __MQTT_
#define  __MQTT_

#include "stdint.h"

#define PARA_SIZE  64
#define BUFF_SIZE  512
#define TOPIC_SIZE 256
#define DATR_SIZE  256

typedef struct{
	unsigned int Fixed_len;
	unsigned int Variable_len;
	unsigned int Payload_len;
	unsigned int Reamining_len;
	unsigned int MessageID;
    unsigned int lenth;
	unsigned char buff[BUFF_SIZE];
	char ClientID[PARA_SIZE];
	char UserName[PARA_SIZE];
	char PassWard[PARA_SIZE];
	char WillTopic[PARA_SIZE];
	char WillData[PARA_SIZE];
	char topic[PARA_SIZE];
	unsigned char data[DATR_SIZE];
}MQTT_CB;

typedef struct{
	char decodekey[128];
	char StringForSignature[256];
	char signtemp[128];
	char sign[128];
	char res[128];
	char signURL[128];
	char resURL[128];
	char PassWardOTA[128];
}Token_CB;

extern MQTT_CB mqtt;
extern Token_CB token;
extern char TopicBuff[1][128];
extern char TopicNum;

void URL_encode(char *data, int data_len, char *outdata);
void MQTT_Init(void);
void MQTT_Connect(unsigned int keepalive);
void MQTT_ConnectWill(unsigned int keepalive, unsigned char willretain, unsigned char willqs, unsigned char clean);
int8_t MQTT_CONNACK(unsigned char *rxdata, unsigned int rxdata_len);
void MQTT_DISCONNECT(void);
void MQTT_SUBSCRIBE(char *topic, char Qs);
int8_t MQTT_SUBACK(unsigned char *rxdata, unsigned int rxdata_len);
void MQTT_UNSUBSCRIBE(char *topic);
int8_t MQTT_UNSUBACK(unsigned char *rxdata, unsigned int rxdata_len);
void MQTT_PINGREQ(void);
int8_t MQTT_PINGRESP(unsigned char *rxdata, unsigned int rxdata_len);
void MQTT_PUBLISH0(char retain,char *topic, unsigned char *data, unsigned int data_len);
void MQTT_PUBLISH1(char dup, char retain,char *topic, unsigned char *data, unsigned int data_len);
void MQTT_PUBLISH2(char dup, char retain,char *topic, unsigned char *data, unsigned int data_len);
int8_t MQTT_ProcessPUBLISH(unsigned char *rxdata, unsigned int rxdata_len, unsigned char *qs, unsigned int *messageid);
void MQTT_PUBACK(unsigned int messageid);
int8_t MQTT_ProcessPUBACK(unsigned char *rxdata, unsigned int rxdata_len, unsigned int *messageid);
void MQTT_PUBREC(unsigned int messageid);
int8_t MQTT_ProcessPUBREC(unsigned char *rxdata, unsigned int rxdata_len, unsigned int *messageid);
void MQTT_PUBREL(unsigned int messageid);
int8_t MQTT_ProcessPUBREL(unsigned char *rxdata, unsigned int rxdata_len, unsigned int *messageid);
void MQTT_PUBCOMP(unsigned int messageid);
int8_t MQTT_ProcessPUBCOMP(unsigned char *rxdata, unsigned int rxdata_len, unsigned int *messageid);

#endif
