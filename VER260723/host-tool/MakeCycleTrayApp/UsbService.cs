using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using HidLibrary;

namespace HIDBrightnessControl
{
    public class UsbService
    {
        private static UsbService _instance;
        public static UsbService Instance => _instance ??= new UsbService();

        private const int VendorId = 0x1A86;
        private const int ProductId = 0xFE07;
        private const int HeartbeatIntervalDefaultMs = 200;
        private const int HeartbeatIntervalMinMs = 100;
        private const int HeartbeatIntervalMaxMs = 2000;
        private const int HeartbeatIntervalStepMs = 100;
        private HidDevice _device;
        private bool _isConnected = false;
        private bool _isScreenOn = true;
        private CancellationTokenSource _cts;
        private readonly object _usbLock = new object();
        private readonly int _heartbeatIntervalMs;

        public event Action<bool> ConnectionStatusChanged;
        public bool IsConnected => _isConnected;

        private UsbService()
        {
            _heartbeatIntervalMs = LoadHeartbeatIntervalMs();
            StartHeartbeatTask();
        }

        public void SetScreenState(bool isOn)
        {
            if (_isScreenOn != isOn)
            {
                _isScreenOn = isOn;
            }
        }

        private void StartHeartbeatTask()
        {
            _cts = new CancellationTokenSource();
            Task.Run(async () =>
            {
                while (!_cts.Token.IsCancellationRequested)
                {
                    if (!_isConnected)
                    {
                        TryConnect();
                        if (!_isConnected)
                        {
                            await Task.Delay(3000); // 重连检测间隔 3秒
                            continue;
                        }
                    }

                    // 已连接状态，执行心跳
                    // 只有在屏幕开启时才发送心跳
                    if (_isConnected)
                    {
                        if (_isScreenOn)
                        {
                            SendHeartbeat();
                        }
                        else
                        {
                            // Heartbeat skipped (Screen Off)
                        }
                        await Task.Delay(_heartbeatIntervalMs);
                    }
                }
            }, _cts.Token);
        }

        private static int LoadHeartbeatIntervalMs()
        {
            string value = ConfigHelper.ReadValue("Settings", "HeartbeatIntervalMs", HeartbeatIntervalDefaultMs.ToString());
            if (!int.TryParse(value, out int parsed))
            {
                parsed = HeartbeatIntervalDefaultMs;
            }

            int normalized = NormalizeHeartbeatIntervalMs(parsed);
            ConfigHelper.WriteValue("Settings", "HeartbeatIntervalMs", normalized.ToString());
            return normalized;
        }

        private static int NormalizeHeartbeatIntervalMs(int value)
        {
            int clamped = Math.Clamp(value, HeartbeatIntervalMinMs, HeartbeatIntervalMaxMs);
            int steps = (int)Math.Round((double)clamped / HeartbeatIntervalStepMs, MidpointRounding.AwayFromZero);
            int normalized = steps * HeartbeatIntervalStepMs;
            return Math.Clamp(normalized, HeartbeatIntervalMinMs, HeartbeatIntervalMaxMs);
        }

        private void TryConnect()
        {
            try 
            {
                // Move Enumerate outside lock to avoid blocking
                var device = HidDevices.Enumerate(VendorId, ProductId).FirstOrDefault();
                
                if (device != null)
                {
                    lock (_usbLock)
                    {
                        if (_isConnected) return;

                        _device = device;
                        _device.OpenDevice();
                        
                        // 验证通信是否正常
                        if (SendHeartbeatInternal())
                        {
                            _isConnected = true;
                            ConnectionStatusChanged?.Invoke(true);
                        }
                        else
                        {
                            _device.CloseDevice();
                            _device = null;
                        }
                    }
                }
            }
            catch (Exception)
            {
                // 忽略枚举或连接过程中的异常，避免程序崩溃
            }
        }

        public bool SendHeartbeat()
        {
            lock (_usbLock)
            {
                return SendHeartbeatInternal();
            }
        }

        private bool SendHeartbeatInternal()
        {
            if (_device == null) return false;

            byte[] report = new byte[65]; // HID Report 64字节 + 1字节ReportID
            report[0] = 0x00; // Report ID
            report[1] = 0x01; // Heartbeat CMD

            try 
            {
                if (_device.Write(report))
                {
                    var data = _device.Read(100); // 100ms timeout
                    // 检查回复：CMD(0x01) + OK(0xAA)
                    if (data.Status == HidDeviceData.ReadStatus.Success && 
                        data.Data.Length >= 3 && 
                        data.Data[1] == 0x01 && 
                        data.Data[2] == 0xAA)
                    {
                        return true;
                    }
                }
            }
            catch
            {
                // 写入或读取异常处理
            }

            // 发送失败，视为断开连接
            _isConnected = false;
            _device?.CloseDevice();
            _device = null;
            ConnectionStatusChanged?.Invoke(false);
            return false;
        }

        public async Task<int> GetBrightnessAsync()
        {
            return await Task.Run(() =>
            {
                lock (_usbLock)
                {
                    if (!_isConnected || _device == null) return -1;

                    byte[] report = new byte[65];
                    report[0] = 0x00;
                    report[1] = 0x03; // Get Brightness CMD

                    if (_device.Write(report))
                    {
                        var data = _device.Read(200);
                        // 检查回复：CMD(0x83) + Brightness
                        if (data.Status == HidDeviceData.ReadStatus.Success && 
                            data.Data.Length >= 3 && 
                            data.Data[1] == 0x83)
                        {
                            return (int)data.Data[2];
                        }
                    }
                    return -1;
                }
            });
        }

        public int GetBrightness()
        {
             lock (_usbLock)
             {
                 if (!_isConnected || _device == null) return -1;

                byte[] report = new byte[65];
                report[0] = 0x00;
                report[1] = 0x03; 

                if (_device.Write(report))
                {
                    var data = _device.Read(200);
                    if (data.Status == HidDeviceData.ReadStatus.Success && 
                        data.Data.Length >= 3 && 
                        data.Data[1] == 0x83)
                    {
                        return data.Data[2];
                    }
                }
                return -1;
             }
        }


        public async Task<bool> SetBrightnessAsync(int brightness)
        {
            return await Task.Run(() =>
            {
                lock (_usbLock)
                {
                    if (!_isConnected || _device == null) return false;

                    byte[] report = new byte[65];
                    report[0] = 0x00;
                    report[1] = 0x02; // Set Brightness CMD
                    report[2] = (byte)Math.Clamp(brightness, 10, 255); // 限制范围 10-255

                    if (_device.Write(report))
                    {
                        var data = _device.Read(200);
                        // 检查回复：CMD(0x02) + OK(0xAA)
                        return data.Status == HidDeviceData.ReadStatus.Success && 
                               data.Data.Length >= 3 && 
                               data.Data[1] == 0x02 && 
                               data.Data[2] == 0xAA;
                    }
                    return false;
                }
            });
        }
        
        public bool SetBrightness(int brightness)
        {
             lock (_usbLock)
             {
                if (!_isConnected || _device == null) return false;

                byte[] report = new byte[65];
                report[0] = 0x00;
                report[1] = 0x02; 
                report[2] = (byte)Math.Clamp(brightness, 10, 255);

                if (_device.Write(report))
                {
                    var data = _device.Read(200);
                    return data.Status == HidDeviceData.ReadStatus.Success && 
                           data.Data.Length >= 3 && 
                           data.Data[1] == 0x02 && 
                           data.Data[2] == 0xAA;
                }
                return false;
             }
        }
    }
}
