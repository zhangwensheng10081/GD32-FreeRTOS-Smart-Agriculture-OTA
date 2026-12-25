/* 指纹录入和识别 */
#include "gd32f30x.h"
#include "main.h"
#include "systick.h"
#include "usart.h"
#include "eeprom.h"
#include "finger.h"
#include "app_os.h"
#include "relay.h"
#include "wifi.h"

uint32_t  Finger_Num;

void Finger_Init(void){U3_Init(57600);}
void Finger_ActiveEvent(void)
{
	uint16_t temp,i;
	uint8_t cmd[64];

	if(Temp_EventFlag != Event_Flag){
		if(Event_Flag&FINGER_TOUCH){
			u1_printf("检测到指纹触摸\r\n");
			u1_printf("验证指纹，红灯表示验证错误，绿灯表示验证成功\r\n");
			cmd[0] = FRAME_HEADER / 256;
			cmd[1] = FRAME_HEADER % 256;
			cmd[2] = Finger_ADR >> 24;
			cmd[3] = Finger_ADR >> 16;
			cmd[4] = Finger_ADR >> 8;
			cmd[5] = Finger_ADR >> 0;
			cmd[6] = FRAME_SIGN_CMD;
			cmd[7] = 0x00;
			cmd[8] = 0x08;
			cmd[9] = 0x32;
			cmd[10] = 0x03;
			cmd[11] = 0xFF;
			cmd[12] = 0xFF;
			cmd[13] = 0x00;
			cmd[14] = 0x00;

    temp = 0;
			for(i=6;i<=14;i++)
				temp += cmd[i];
			cmd[15] = temp / 256;
			cmd[16] = temp % 256;
			u3_TxData(cmd,17);
		}else if(Event_Flag&FINGER_ADD_ADMIN){
			if(info.finger_admin == 0){
				u1_printf("当前进行添加管理员操作\r\n");
				u1_printf("请输入6位数字形式管理员密码\r\n\r\n");
				Finger_Num = 0;
			}else{
				u1_printf("当前已存在管理员\r\n");
				Event_Flag &=~ FINGER_ADD_ADMIN;
			}
		}else if((Event_Flag&FINGER_ADD_PRINT)&&(Event_Flag&FINGER_VERIFY_PASSWORD)){
			u1_printf("添加指纹前，请先验证管理员密码\r\n");
			u1_printf("请输入6位数字形式管理员密码\r\n\r\n");
		}else if((Event_Flag&FINGER_CLEAR_PRINT)&&(Event_Flag&FINGER_VERIFY_PASSWORD)){
			u1_printf("删除管理员并清空指纹库前，请先验证管理员密码\r\n");
			u1_printf("请输入6位数字形式管理员密码\r\n\r\n");
		}
		Temp_EventFlag = Event_Flag;
	}
}

void Finger_PassiveEvent(uint8_t *data, uint16_t datalen)
{
	uint16_t temp,i;
	uint16_t finger_id;
	char postdata[128];

	if(datalen<12 || datalen!=9U+((uint32_t)data[7]<<8)+data[8])return;
    temp = 0;
	for(i=6;i<=(datalen-3);i++)
		temp += data[i];

	if(temp == (data[datalen-2]*256+data[datalen-1])){
		if((data[0]==0xEF)&&(data[1]==0x01)){
			if(((data[2]<<24)|(data[3]<<16)|(data[4]<<8)|(data[5]<<0)) == Finger_ADR){
				if(data[6]==0x07){
					if((data[7]*256+data[8])==0x0003){
						if(data[9] == 0x00){
							u1_printf("删除管理员并清空指纹库成功\r\n\r\n");
							info.finger_admin = 0;
							info.finger_IDcounter = 0;
							EEprom_WriteData(0,&info,INFO_STRUCT_LEN);
							Event_Flag &=~ FINGER_ADMIN_EXIST;
						}
					}else if((data[7]*256+data[8])==0x0005){
						Event_Flag &=~ FINGER_ADD_PRINT;
						if(data[9] == 0x00){
							if((data[10] == 0x06)&&(data[11] == 0xF2)){
								u1_printf("添加指纹成功\r\n\r\n");
								EEprom_WriteData(0,&info,INFO_STRUCT_LEN);
							}
						}else if(data[9] == 0x26){
							u1_printf("操作超时\r\n\r\n");
							info.finger_IDcounter--;
						}else if(data[9] == 0x27){
							u1_printf("指纹已存在\r\n\r\n");
							info.finger_IDcounter--;
						}
					}else if((data[7]*256+data[8])==0x0008){
						if(data[9] == 0x00){
							if(data[10] == 0x05){
								finger_id = data[11]*256+data[12];
								u1_printf("指纹成功识别\r\n\r\n");
								info.Finger_ID = finger_id;
								App_OpenLock();

								u1_printf("打开电磁锁\r\n");

								if(Event_Flag&MQTT_SUB){
									memset(postdata,0,128);
									sprintf(postdata,"{\"id\":\"%d\",\"params\":{\"Finger_ID\":{\"value\":%d}}}",++Message_ID,finger_id);
									WiFi_PropertyPost(postdata);
									u1_printf("已上报指纹开锁\r\n");
								}
							}
						}else if(data[9] == 0x09){
							u1_printf("指纹识别失败\r\n\r\n");
							info.Finger_ID = 0;

							if(Event_Flag&MQTT_SUB){
								memset(postdata,0,128);
								sprintf(postdata,"{\"id\":\"%d\",\"params\":{\"Finger_ID\":{\"value\":0}}}",++Message_ID);
								WiFi_PropertyPost(postdata);
								u1_printf("已上报指纹识别失败\r\n");
							}
						}else if(data[9] == 0x24){
							u1_printf("当前指纹库空，按键时长5-10秒，可进行添加指纹操作\r\n\r\n");
						}
					}
				}else{
					u1_printf("指纹识别模块数据包标识错误\r\n\r\n");
				}
			}else{
				u1_printf("指纹识别模块数据地址错误\r\n\r\n");
			}
		}else{
			u1_printf("指纹识别模块数据帧头错误\r\n\r\n");
		}
	}else{
		u1_printf("指纹识别模块数据校验错误\r\n\r\n");
	}
}

void U1_FingerEvent(uint8_t *data, uint16_t datalen)
{
	int temp[6];
	uint8_t i;
	uint8_t cmd[64];

	if(Event_Flag&FINGER_ADD_ADMIN){
		if(datalen == 6){
			if(sscanf((char *)data,"%1d%1d%1d%1d%1d%1d",&temp[0],&temp[1],&temp[2],&temp[3],&temp[4],&temp[5])==6){
				sscanf((char *)data,"%d",&info.finger_password);
				u1_printf("管理员已添加\r\n\r\n");
				info.finger_admin = ADMIN_DATA;
				EEprom_WriteData(0,&info,INFO_STRUCT_LEN);
				Event_Flag |= FINGER_ADMIN_EXIST;
				Event_Flag &=~ FINGER_ADD_ADMIN;
				u1_printf("当前已存指纹数量：%d\r\n",info.finger_IDcounter);
				u1_printf("按键时长5-10秒，可进行添加指纹操作\r\n");
				u1_printf("按键时长大于20秒，可删除管理员并清空所有现有指纹库\r\n\r\n");
			}else{
				Finger_Num++;
				u1_printf("格式错误，请重新输入\r\n");
				if(Finger_Num >= Finger_NumMax){
					u1_printf("本次操作失败\r\n\r\n");
					Event_Flag &=~ FINGER_ADD_ADMIN;
				}else{
					u1_printf("剩余操作次数：%d\r\n",3-Finger_Num);
				}
			}
		}else{
			Finger_Num++;
			u1_printf("格式错误，请重新输入\r\n");
			if(Finger_Num >= Finger_NumMax){
				u1_printf("本次操作失败\r\n");
				Event_Flag &=~ FINGER_ADD_ADMIN;
			}else{
				u1_printf("剩余操作次数：%d\r\n",3-Finger_Num);
			}
		}
	}

	if(Event_Flag&FINGER_VERIFY_PASSWORD){
		if(datalen == 6){
			if(sscanf((char *)data,"%1d%1d%1d%1d%1d%1d",&temp[0],&temp[1],&temp[2],&temp[3],&temp[4],&temp[5])==6){
				sscanf((char *)data,"%d",&temp[0]);
				if(info.finger_password == temp[0]){
					u1_printf("管理员密码验证正确\r\n");
					Event_Flag &=~ FINGER_VERIFY_PASSWORD;
					if(Event_Flag&FINGER_ADD_PRINT){
						u1_printf("准备添加指纹，共计按压4次，每次模块绿灯亮时抬手\r\n");
						info.finger_IDcounter++;
						cmd[0] = FRAME_HEADER / 256;
						cmd[1] = FRAME_HEADER % 256;
						cmd[2] = Finger_ADR >> 24;
						cmd[3] = Finger_ADR >> 16;
						cmd[4] = Finger_ADR >> 8;
						cmd[5] = Finger_ADR >> 0;
						cmd[6] = FRAME_SIGN_CMD;
						cmd[7] = 0x00;
						cmd[8] = 0x08;
						cmd[9] = 0x31;
						cmd[10] = info.finger_IDcounter / 256;
						cmd[11] = info.finger_IDcounter % 256;
						cmd[12] = 0x04;
						cmd[13] = 0x00;
						cmd[14] = 0x11;
						temp[0] = 0;
						for(i=6;i<=14;i++)
							temp[0] += cmd[i];
						cmd[15] = temp[0] / 256;
						cmd[16] = temp[0] % 256;
						u3_TxData(cmd,17);
					}else if(Event_Flag&FINGER_CLEAR_PRINT){
						u1_printf("准备删除管理员并清空所有现有指纹库\r\n");
						Event_Flag &=~ FINGER_CLEAR_PRINT;
						cmd[0] = FRAME_HEADER / 256;
						cmd[1] = FRAME_HEADER % 256;
						cmd[2] = Finger_ADR >> 24;
						cmd[3] = Finger_ADR >> 16;
						cmd[4] = Finger_ADR >> 8;
						cmd[5] = Finger_ADR >> 0;
						cmd[6] = FRAME_SIGN_CMD;
						cmd[7] = 0x00;
						cmd[8] = 0x03;
						cmd[9] = 0x0D;
						temp[0] = 0;
						for(i=6;i<=9;i++)
							temp[0] += cmd[i];
						cmd[10] = temp[0] / 256;
						cmd[11] = temp[0] % 256;
						u3_TxData(cmd,12);
					}
				}else{
					u1_printf("管理员密码错误，请重新输入\r\n");
					Finger_Num++;
					if(Finger_Num >= Finger_NumMax){
						u1_printf("本次操作失败\r\n\r\n");
						Event_Flag &=~ FINGER_ADD_PRINT;
						Event_Flag &=~ FINGER_VERIFY_PASSWORD;
					}else{
						u1_printf("剩余操作次数：%d\r\n",3-Finger_Num);
					}
				}
			}else{
				Finger_Num++;
				u1_printf("格式错误，请重新输入\r\n");
				if(Finger_Num >= Finger_NumMax){
					u1_printf("本次操作失败\r\n\r\n");
					Event_Flag &=~ FINGER_ADD_PRINT;
					Event_Flag &=~ FINGER_VERIFY_PASSWORD;
				}else{
					u1_printf("剩余操作次数：%d\r\n",3-Finger_Num);
				}
			}
		}else{
			Finger_Num++;
			u1_printf("格式错误，请重新输入\r\n");
			if(Finger_Num >= Finger_NumMax){
				u1_printf("本次操作失败\r\n");
				Event_Flag &=~ FINGER_ADD_PRINT;
				Event_Flag &=~ FINGER_VERIFY_PASSWORD;
			}else{
				u1_printf("剩余操作次数：%d\r\n",3-Finger_Num);
			}
		}
	}
}
