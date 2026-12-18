/********************************** (C) COPYRIGHT *******************************
 * File Name  : usbd_compatibility_hid.h
 * Author     : WCH
 * Version    : v0.01
 * Date       : 2023/04/06
 * Description:
*******************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for 
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/

#ifndef USER_USBD_COMPATIBILITY_HID_H_
#define USER_USBD_COMPATIBILITY_HID_H_

#include "debug.h"
#include "string.h"
#include "ch32x035_usbfs_device.h"

#define SET_REPORT_DEAL_OVER          0x00
#define SET_REPORT_WAIT_DEAL          0x01

// 协议命令定义
#define HID_CMD_HEARTBEAT             0x01
#define HID_CMD_SET_BRIGHTNESS        0x02
#define HID_CMD_GET_BRIGHTNESS        0x03
#define HID_CMD_RET_BRIGHTNESS        0x83 // 获取亮度的回复

#define HID_STATUS_OK                 0xAA // 操作成功标志

extern uint8_t  HID_Report_Buffer[64];               // HID Report Buffer
extern volatile uint8_t HID_Set_Report_Flag;

void Process_Protocol_Command(uint8_t *data, uint16_t len);
void HID_Set_Report_Deal(void);
void HID_Send_Report(uint8_t *data, uint8_t len);
void HID_Data_Process(void);

#endif /* USER_USBD_COMPATIBILITY_HID_H_ */
