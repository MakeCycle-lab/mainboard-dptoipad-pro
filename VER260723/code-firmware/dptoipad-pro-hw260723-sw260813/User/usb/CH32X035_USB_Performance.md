# CH32X035 USB 硬件性能分析报告

## 1. 概述
CH32X035 系列 MCU 内置了高性能的 USBFS (USB Full Speed) 控制器，支持 USB 2.0 规范。其最大的特色是集成了 USB PD (Power Delivery) 物理层，使其非常适合需要 USB 通信和快充协议支持的应用场景。

## 2. 核心硬件性能指标

### 2.1 传输速率
*   **标准支持**: USB 2.0
*   **工作模式**: 
    *   全速 (Full Speed): 12 Mbps
    *   低速 (Low Speed): 1.5 Mbps
*   **PHY**: 内置 USB PHY，无需外部收发器，有效降低 BOM 成本。

### 2.2 端点 (Endpoints) 资源
根据工程代码 (`ch32x035_usbfs_device.h`) 和硬件定义分析：
*   **端点数量**: 支持 **8 个** 双向端点 (EP0 ~ EP7)。
*   **传输类型**: 支持控制 (Control)、批量 (Bulk)、中断 (Interrupt) 和同步 (Isochronous) 传输。
*   **最大包长 (Max Packet Size)**:
    *   控制/批量/中断传输: 64 字节 (FS模式下)
    *   同步传输: 可达 1023 字节 (参考 `DEF_USBD_FS_ISO_PACK_SIZE` 定义)

### 2.3 缓冲区与 DMA
*   **DMA 支持**: **支持**。
    *   分析代码 `USBFSD->UEP0_DMA = (uint32_t)USBFS_EP0_Buf;` 可知，USB 控制器支持 DMA 直接访问内存，这意味着数据传输不需要 CPU 频繁参与搬运，大大提高了效率，释放了 CPU 资源用于处理其他任务。
*   **缓冲区管理**: 支持灵活的缓冲区配置。

### 2.4 电源与 IO 配置
*   **上下拉电阻**: 内置软件可控的上拉/下拉电阻。
    *   代码中可见 `AFIO->CTLR` 配置 `UDP_PUE_1K5` (1.5kΩ 上拉，用于全速设备) 或 `UDP_PUE_10K`。
    *   这意味着不需要在 PCB 上焊接外部上拉电阻，且软件可以控制设备连接/断开状态（Soft Connect/Disconnect）。
*   **电压支持**: 支持 3.3V 和 5V 电源模式配置。

## 3. 特色功能：USB PD (Power Delivery)
*   **PD 支持**: CH32X035 硬件支持 USB PD 协议。
    *   工程中包含 `ch32x035_usbpd.h`，表明硬件具备 PD 通信能力。
    *   虽然当前 Device 代码中可能默认禁用了 PD (`USBFS_UD_PD_DIS`)，但通过配置寄存器即可启用。
    *   这使得该 MCU 非常适合开发 PD 诱骗器、电子标记线缆 (E-Marker) 或支持 PD 充电的设备。

## 4. 当前工程代码结构分析
用户提到“似乎没有 USB 底层的代码”，实际上底层代码已经包含在工程中，只是形式比较紧凑：

*   **底层驱动**: 位于 `User\usb\ch32x035_usbfs_device.c`。
    *   这个文件直接操作 USB 寄存器 (如 `USBFSD->BASE_CTRL`, `USBFSD->UEP0_CTRL_H`)，实现了 USB 设备的初始化、端点配置和中断处理。
    *   这种“寄存器级”的操作方式是最高效的底层实现，省去了庞大的中间件层。
*   **寄存器定义**: 位于 `Peripheral\inc\ch32x035_usb.h`。
*   **描述符**: 位于 `User\usb\usb_desc.c`，定义了设备类型（如 HID）、VID/PID 等。

## 5. 总结
CH32X035 的 USB 外设性能在同级别 MCU 中非常出色，特别是 **8 个端点**、**DMA 支持** 以及 **内置 USB PD PHY** 是其核心优势。当前工程已经包含了完整的底层驱动代码，可以直接基于 `ch32x035_usbfs_device.c` 进行上层应用（如 HID、CDC、MSC）的开发。
