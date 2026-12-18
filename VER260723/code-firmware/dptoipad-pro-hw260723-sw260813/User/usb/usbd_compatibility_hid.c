/********************************** (C) COPYRIGHT *******************************
 * File Name  : usbd_compatibility_hid.c
 * Author     : WCH
 * Version    : v0.01
 * Date       : 2023/04/06
 * Description:
*******************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for 
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/
#include <ch32x035_usbfs_device.h>
#include "debug.h"
#include "string.h"
#include "usbd_compatibility_hid.h"
#include "../Drivers/pwm.h"
#include "../Drivers/led.h"

// 引用外部变量
extern volatile uint8_t heartbeat_timeout;
extern volatile uint8_t host_active_flag;
extern volatile uint8_t wake_up_by_key_flag;

__attribute__ ((aligned(4))) uint8_t  HID_Report_Buffer[64];              // HID Report Buffer
volatile uint8_t HID_Set_Report_Flag = SET_REPORT_DEAL_OVER;               // HID SetReport flag

/*********************************************************************
 * @fn      Process_Protocol_Command
 *
 * @brief   统一处理接收到的数据
 *
 * @return  none
 */
void Process_Protocol_Command(uint8_t *data, uint16_t len)
{
    uint8_t cmd;
    uint8_t *pPayload;
    uint16_t payload_len;
    uint8_t ret_buf[64] = {0};
    
    if (len == 0) return;

    // 简单的兼容性处理：如果第一个字节是0x00且长度>1，可能是Report ID，跳过
    if (data[0] == 0x00 && len > 1) {
        cmd = data[1];
        pPayload = &data[2];
        payload_len = len - 2;
    } else {
        cmd = data[0];
        pPayload = &data[1];
        payload_len = len - 1;
    }

    switch(cmd)
    {
        case HID_CMD_HEARTBEAT:
            // 收到心跳，清零超时计数
            heartbeat_timeout = 0; 
            host_active_flag = 1;
            wake_up_by_key_flag = 0; // 收到心跳，清除按键唤醒标志，恢复正常接管状态
            
            // 添加回复：原样返回 CMD，表示收到
            ret_buf[0] = HID_CMD_HEARTBEAT;
            ret_buf[1] = HID_STATUS_OK; // 0xAA 表示收到心跳
            HID_Send_Report(ret_buf, 64);
            break;

        case HID_CMD_SET_BRIGHTNESS:
            // ... (省略之前的解析逻辑) ...
            if (payload_len >= 1)
            {
                uint8_t new_brightness = pPayload[0];
                
                // 简单的兼容性处理
                if (payload_len >= 2 && pPayload[0] <= 1 && pPayload[1] >= BRIGHTNESS_MIN) {
                     new_brightness = pPayload[1];
                }
                 
                if (new_brightness > BRIGHTNESS_MAX) new_brightness = BRIGHTNESS_MAX;
                if (new_brightness < BRIGHTNESS_MIN) new_brightness = BRIGHTNESS_MIN;
                
                brightness_ctrl.current_brightness = new_brightness;
                set_pwm_duty(brightness_ctrl.current_brightness);
                
                // 添加回复：返回 CMD, STATUS_OK 和 设置后的亮度
                ret_buf[0] = HID_CMD_SET_BRIGHTNESS;
                ret_buf[1] = HID_STATUS_OK;
                ret_buf[2] = brightness_ctrl.current_brightness;
                HID_Send_Report(ret_buf, 64);
            }
            break;

        case HID_CMD_GET_BRIGHTNESS:
            ret_buf[0] = HID_CMD_RET_BRIGHTNESS;
            ret_buf[1] = brightness_ctrl.current_brightness;
            HID_Send_Report(ret_buf, 64);
            break;

        default:
            break;
    }
}

/*********************************************************************
 * @fn      HID_Set_Report_Deal
 *
 * @brief   print hid set report data
 *
 * @return  none
 */
void HID_Set_Report_Deal()
{
    if (HID_Set_Report_Flag == SET_REPORT_WAIT_DEAL)
    {
        // 处理通过控制传输收到的数据 (Set Report)
        // HID_Report_Buffer 包含完整的数据（包括可能的 Report ID）
        // 标准 Set Report 长度在 Setup 包里，但这里 buffer 是定长 64
        // 我们假设有效数据在前面
        Process_Protocol_Command(HID_Report_Buffer, 64);

        HID_Set_Report_Flag = SET_REPORT_DEAL_OVER;
        USBFSD->UEP0_TX_LEN  = 0;
        USBFSD->UEP0_CTRL_H =  USBFS_UEP_T_RES_ACK | USBFS_UEP_T_TOG;
    }
}

/*********************************************************************
 * @fn      HID_Send_Report
 *
 * @brief   Send HID report to host via EP2
 *
 * @return  none
 */
void HID_Send_Report(uint8_t *data, uint8_t len)
{
    if( USBFS_Endp_Busy[ DEF_UEP2 ] == 0 )
    {
        USBFS_Endp_Busy[ DEF_UEP2 ] = 0x01;
        if(len > 64) len = 64;
        
        memcpy( USBFS_EP2_Buf, data, len );
        USBFSD->UEP2_TX_LEN = len;
        USBFSD->UEP2_CTRL_H = (USBFSD->UEP2_CTRL_H & ~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_ACK;
    }
}

/*********************************************************************
 * @fn      HID_Data_Process
 *
 * @brief   Process received HID data from RingBuffer
 *
 * @return  none
 */
void HID_Data_Process( void )
{
    uint8_t *pData;
    uint8_t len;

    // 检查 RingBuffer 中是否有待处理的数据包
    if( RingBuffer_Comm.RemainPack )
    {
        // 获取数据指针
        pData = &Data_Buffer[RingBuffer_Comm.DealPtr * DEF_USBD_FS_PACK_SIZE];
        len = RingBuffer_Comm.PackLen[RingBuffer_Comm.DealPtr];
        
        // 处理数据
        Process_Protocol_Command(pData, len);

        // 处理完毕，更新 RingBuffer 指针
        NVIC_DisableIRQ(USBFS_IRQn); // 临界区保护
        RingBuffer_Comm.RemainPack--;
        RingBuffer_Comm.DealPtr++;
        if(RingBuffer_Comm.DealPtr == DEF_Ring_Buffer_Max_Blks)
        {
            RingBuffer_Comm.DealPtr = 0;
        }
        
        // 如果之前因为缓冲区满而停止接收，现在恢复接收
        if(RingBuffer_Comm.StopFlag == 1)
        {
            if(RingBuffer_Comm.RemainPack < (DEF_Ring_Buffer_Max_Blks - DEF_RING_BUFFER_REMINE))
            {
                USBFSD->UEP1_CTRL_H = (USBFSD->UEP1_CTRL_H & ~USBFS_UEP_R_RES_MASK) | USBFS_UEP_R_RES_ACK;
                RingBuffer_Comm.StopFlag = 0;
            }
        }
        NVIC_EnableIRQ(USBFS_IRQn);
    }
}




