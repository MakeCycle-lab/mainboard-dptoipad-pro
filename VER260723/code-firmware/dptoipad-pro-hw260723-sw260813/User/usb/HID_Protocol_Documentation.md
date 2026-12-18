# HID 通信协议与工作原理说明文档

> **注意**: 本文档记录了截至 2026-01-07 的代码实现逻辑。随着项目迭代，后续代码可能会发生变更，请以最新代码为准。

## 1. 概述
本项目实现了一个基于 USB HID 的设备（设备名称：**MakeCycle**），主要用于与上位机（PC）进行通信，实现心跳检测和亮度控制功能。上位机通过发送 HID 报文控制下位机的背光亮度，并维持心跳连接。

## 2. 通信协议

### 2.1 报文格式
通信采用标准的 HID Report 格式，固定包长为 64 字节。
*   **PID**: `0xFE07`
*   **VID**: `0x1A86`

### 2.2 命令定义

| 命令名称 | 命令字 (CMD) | 方向 | 数据载荷 (Payload) | 说明 |
| :--- | :---: | :---: | :--- | :--- |
| **心跳包** | `0x01` | OUT (PC -> Dev) | 无 | 上位机发送心跳 |
| **心跳响应** | `0x01` | IN (Dev -> PC) | `[0]`: 0xAA (OK标志) | 下位机收到心跳后回复 |
| **设置亮度** | `0x02` | OUT (PC -> Dev) | `[0]`: 亮度值 (10-255) | 设置新亮度 |
| **设置响应** | `0x02` | IN (Dev -> PC) | `[0]`: 0xAA (OK标志)<br>`[1]`: 实际生效亮度 | 返回 OK 及生效值 |
| **查询亮度** | `0x03` | OUT (PC -> Dev) | 无 | 查询当前亮度 |
| **查询响应** | `0x83` | IN (Dev -> PC) | `[0]`: 当前亮度值 | 返回当前亮度 |

### 2.3 通信数据包示例
以下示例均展示 **HID Report (64字节)** 的前几个字节，未展示部分默认为 `0x00`。
*注意：在 Windows HID API 中，通常 Report ID (0x00) 占据第一个字节，实际数据从第二个字节开始。下位机代码处理的是有效数据载荷。*

#### 1. 心跳交互
*   **发送 (PC)**: `01 00 00 ...` (仅包含 CMD)
*   **接收 (Dev)**: `01 AA 00 ...` (CMD + OK标志)

#### 2. 设置亮度 (例如设为 100 / 0x64)
*   **发送 (PC)**: `02 64 00 ...` (CMD + 亮度值)
*   **接收 (Dev)**: `02 AA 64 00 ...` (CMD + OK标志 + 确认生效的亮度)

#### 3. 查询亮度 (例如当前亮度为 112 / 0x70)
*   **发送 (PC)**: `03 00 00 ...` (仅包含 CMD)
*   **接收 (Dev)**: `83 70 00 ...` (回复CMD + 当前亮度值)

### 2.4 状态码
*   `HID_STATUS_OK` (0xAA): 表示操作成功。

## 3. 下位机 (Device) 工作流程

### 3.1 初始化与枚举
1.  **系统初始化**: 初始化 GPIO、PWM、Timer、Flash 和 USB 模块。
2.  **上电检查**: 检查 HPD 信号，如果正常则开启 USB 和背光；如果异常则闪烁 LED 报错。
3.  **USB 枚举**: 响应主机的枚举请求，配置为 HID 设备。

### 3.2 缓冲区管理 (RingBuffer)
为了防止数据丢失和处理拥塞，接收端使用了环形缓冲区机制。
1.  **中断接收**: 
    *   当 USB 端点接收到数据时，触发 `USBFS_IRQHandler`。
    *   中断服务程序将数据直接存入 `Data_Buffer` 中的当前块。
    *   增加 `RemainPack` 计数，并更新写指针。
2.  **主循环处理**:
    *   主循环 (`task_run`) 调用 `HID_Data_Process()`。
    *   检查 `RemainPack` 是否大于 0。
    *   从 `Data_Buffer` 取出数据块，调用 `Process_Protocol_Command()` 进行协议解析。
    *   处理完成后，减少 `RemainPack` 计数，更新读指针。
3.  **流控机制**:
    *   如果缓冲区快满了（剩余空间不足 `DEF_RING_BUFFER_REMINE`），中断中会暂时回复 NAK，停止接收数据。
    *   当主循环处理了部分数据，释放了空间后，会重新使能接收端点 (ACK)。

### 3.3 协议处理逻辑 (`Process_Protocol_Command`)
1.  **心跳包 (0x01)**:
    *   清零 `heartbeat_timeout` 计数器。
    *   设置 `host_active_flag = 1`，标记上位机在线。
    *   设置 `bl_status_by_heartbeat = 1`，确保背光开启。
    *   **关键点**: 如果之前是由按键唤醒的 (`wake_up_by_key_flag == 1`)，此时收到心跳会清除该标志，表示控制权交还给上位机。
    *   回复 `01 AA`。
2.  **设置亮度 (0x02)**:
    *   更新全局变量 `brightness_ctrl.current_brightness`。
    *   调用 `set_pwm_duty` 立即调整 PWM 占空比。
    *   回复 `02 AA [亮度值]`。
3.  **查询亮度 (0x03)**:
    *   读取 `brightness_ctrl.current_brightness`。
    *   回复 `83 [亮度值]`。

### 3.4 亮度保存机制
这是一个跨模块协作的设计：
1.  **HID 模块**: 收到命令直接修改亮度并生效，不负责保存。
2.  **Main 模块 (状态机)**:
    *   主循环中的 `save_state` 状态机持续监控 `current_brightness` 和 `last_saved_brightness`。
    *   **自动检测**: 一旦发现两者不一致，状态机自动启动。
    *   **防抖机制**: 如果用户连续调整亮度（导致 `current_brightness` 不断变化），状态机会不断重置延时定时器，处于 `WAITING` 或 `DELAY` 状态。
    *   **最终保存**: 只有当亮度稳定保持一段时间（`BRIGHTNESS_SAVE_DELAY`），才会执行 Flash 写入操作，并触发 LED 闪烁提示。

### 3.5 心跳超时与唤醒逻辑
1.  **超时检测**:
    *   `heartbeat_check_timer` 每秒触发一次。
    *   如果 `host_active_flag` 为真，则增加 `heartbeat_timeout`。
    *   如果 `heartbeat_timeout > 5秒`:
        *   若 `wake_up_by_key_flag` 为真（按键唤醒模式）：清除标志，认为上位机已死，不再强制关屏，维持当前亮度。
        *   若为普通模式：**强制关闭背光**，进入省电模式。
2.  **按键唤醒**:
    *   在背光因超时关闭的状态下，按下任意键。
    *   恢复背光和亮度。
    *   设置 `wake_up_by_key_flag = 1`，标记为临时唤醒。
    *   重置超时计数器。

## 4. 上位机 (PC) 工作流程

### 4.1 连接管理
1.  **自动连接**:
    *   程序启动后，后台任务 (`StartHeartbeatTask`) 自动运行。
    *   每 3 秒尝试枚举 VID `0x1A86` PID `0xFE07` 的设备。
    *   如果找到设备，尝试打开并发送一次心跳包验证。
    *   验证成功则标记 `_isConnected = true`。
2.  **断线重连**:
    *   如果在心跳发送或读写过程中发生异常，立即标记断开连接。
    *   关闭设备句柄，触发重连循环。

### 4.2 心跳机制
*   **发送频率**: 每 **1秒** 发送一次。
*   **内容**: `01` (CMD)。
*   **预期回复**: `01 AA`。
*   **作用**: 告知下位机 PC 依然在线，防止下位机超时关闭背光。
*   **屏幕状态联动**:
    *   上位机监听系统电源广播 (`WM_POWERBROADCAST`)。
    *   当监听到屏幕关闭 (`GUID_CONSOLE_DISPLAY_STATE` 或 `GUID_MONITOR_POWER_ON` 变为 Off) 时，**暂停发送心跳**。
    *   下位机因收不到心跳，在超时（5秒）后会自动关闭背光，实现与主机屏幕同步熄灭。
    *   当屏幕唤醒时，恢复心跳发送，下位机收到心跳后自动点亮背光。

### 4.3 亮度控制
*   **读取亮度**:
    *   发送 `03` 命令。
    *   等待回复 `83 [亮度值]`。
    *   更新 UI 滑块位置。
*   **设置亮度**:
    *   用户拖动滑块时触发。
    *   发送 `02 [亮度值]` 命令。
    *   等待回复 `02 AA [确认值]`。
    *   **注意**: 为防止发送过快，上位机 UI 层通常会做节流处理，或者下位机依靠 RingBuffer 缓冲处理。

### 4.4 配置持久化 (INI)
程序使用根目录下的 `config.ini` 文件保存用户设置，确保用户偏好在重启后保留。
*   **实现**: `ConfigHelper.cs` 封装了 Win32 API (`WritePrivateProfileString`, `GetPrivateProfileString`) 进行读写。
*   **配置项**:
    *   `[Settings] Language`: 界面语言设置 ("English" 或 "Chinese")。
    *   `[Settings] AutoStart`: 开机自启状态 ("1" 或 "0")。
*   **同步逻辑**:
    *   程序启动时优先读取 INI 文件中的配置。
    *   **自启同步**: `CheckAutoStartStatus` 方法会对比 INI 配置与 Windows 注册表 (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`) 的实际状态。如果 INI 记录为开启但注册表缺失，程序会自动尝试修复注册表项。

### 4.5 窗口行为与托盘
为了提供更好的后台驻留体验，程序实现了托盘化管理：
*   **关闭即隐藏**: 点击主窗口右上角的“关闭”按钮**不会退出程序**，而是将窗口隐藏到系统托盘。
*   **托盘交互**:
    *   **显示**: 双击托盘图标，或在托盘右键菜单选择 "Show"，可重新唤出主窗口。
    *   **退出**: 只有通过托盘右键菜单的 "Exit" 选项，才能彻底关闭程序（此时会调用 `ForceClose` 绕过隐藏逻辑）。
*   **单实例互斥**: `App.xaml.cs` 中使用 `Mutex` 确保同一时间只有一个程序实例运行，避免冲突。

## 5. 代码文件索引

### 下位机 (Firmware)
*   **协议处理**: [usbd_compatibility_hid.c](file:///c:\Users\areyouok\Desktop\DPTOIPADV4.1_X035_260107\User\usb\usbd_compatibility_hid.c)
*   **主循环逻辑**: [main.c](file:///c:\Users\areyouok\Desktop\DPTOIPADV4.1_X035_260107\User\main.c)
*   **USB 描述符**: [usb_desc.c](file:///c:\Users\areyouok\Desktop\DPTOIPADV4.1_X035_260107\User\usb\usb_desc.c)

### 上位机 (Software)
*   **USB 服务**: `UsbService.cs` (负责连接、心跳、读写底层逻辑)
*   **主窗口**: `MainWindow.xaml.cs` (负责 UI 交互、滑块事件、窗口生命周期)
*   **配置管理**: `ConfigHelper.cs` (负责 INI 文件读写)
*   **入口程序**: `App.xaml.cs` (负责程序启动、托盘图标初始化、Mutex 单例检查)

---
*文档更新时间: 2026-01-08*
