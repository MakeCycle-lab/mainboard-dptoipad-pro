using System;
using System.Windows;
using System.Windows.Input;
using System.Windows.Interop;
using System.Runtime.InteropServices;
using System.IO;
using Microsoft.Win32;
using Forms = System.Windows.Forms;
using Drawing = System.Drawing;

namespace HIDBrightnessControl
{
    public partial class MainWindow : Window
    {
        private bool _isEnglish = true;
        private bool _ignoreChanges = false;
        // private Forms.NotifyIcon _notifyIcon; // Removed duplicate tray icon
        private bool _isExplicitExit = false;

        public void ForceClose()
        {
            _isExplicitExit = true;
            this.Close();
        }

        #region Win32 Power Management
        [DllImport("user32.dll", SetLastError = true)]
        private static extern IntPtr RegisterPowerSettingNotification(IntPtr hRecipient, ref Guid PowerSettingGuid, int Flags);

        [DllImport("user32.dll", SetLastError = true)]
        private static extern bool UnregisterPowerSettingNotification(IntPtr Handle);

        private const int WM_POWERBROADCAST = 0x0218;
        private const int PBT_POWERSETTINGCHANGE = 0x8013;

        // GUID_CONSOLE_DISPLAY_STATE: 6FE3BE68-A7F3-4462-B1E9-209389E6B59D
        private static Guid GUID_CONSOLE_DISPLAY_STATE = new Guid(0x6FE3BE68, 0xA7F3, 0x4462, 0xB1, 0xE9, 0x20, 0x93, 0x89, 0xE6, 0xB5, 0x9D);
        
        // GUID_MONITOR_POWER_ON: 02731015-4510-4526-99E6-E5A17EBD1AEA
        private static Guid GUID_MONITOR_POWER_ON = new Guid(0x02731015, 0x4510, 0x4526, 0x99, 0xE6, 0xE5, 0xA1, 0x7E, 0xBD, 0x1A, 0xEA);

        private const int DEVICE_NOTIFY_WINDOW_HANDLE = 0x00000000;

        private IntPtr _powerNotifyHandle;
        private IntPtr _monitorNotifyHandle;
        #endregion

        private HwndSource _messageHook;

        public MainWindow()
        {
            InitializeComponent();
            
            // 1. 初始化语言
            string lang = ConfigHelper.ReadValue("Settings", "Language", "English");
            _isEnglish = (lang == "English");
            UpdateLanguage(); // 确保初始界面语言正确

            // 2. 初始化自动启动状态
            CheckAutoStartStatus();

            UsbService.Instance.ConnectionStatusChanged += OnConnectionStatusChanged;
            UpdateStatus(UsbService.Instance.IsConnected);

            InitializePowerNotify();
            // InitializeTrayIcon(); // Removed duplicate tray icon
        }
/*
        private void InitializeTrayIcon()
        {
            _notifyIcon = new Forms.NotifyIcon();
            try
            {
                // 尝试从当前可执行文件提取图标
                string exePath = System.Diagnostics.Process.GetCurrentProcess().MainModule.FileName;
                _notifyIcon.Icon = Drawing.Icon.ExtractAssociatedIcon(exePath);
            }
            catch
            {
                // 如果提取失败，可以使用默认图标或忽略
            }
            
            _notifyIcon.Text = "HID Brightness Control";
            _notifyIcon.Visible = true;

            // 双击显示窗口
            _notifyIcon.DoubleClick += (s, e) => ShowWindow();

            // 右键菜单
            var contextMenu = new Forms.ContextMenuStrip();
            contextMenu.Items.Add("Show", null, (s, e) => ShowWindow());
            contextMenu.Items.Add("Exit", null, (s, e) => ExitApplication());
            _notifyIcon.ContextMenuStrip = contextMenu;
        }

        private void ShowWindow()
        {
            this.Show();
            this.WindowState = WindowState.Normal;
            this.Activate();
        }

        private void ExitApplication()
        {
            _isExplicitExit = true;
            this.Close();
        }
*/
        private void InitializePowerNotify()
        {
            try
            {
                // 创建一个仅仅用于接收消息的 HwndSource
                var parameters = new HwndSourceParameters("PowerNotifyWindow")
                {
                    ParentWindow = IntPtr.Zero,
                    WindowStyle = 0,
                    Width = 0,
                    Height = 0,
                    PositionX = 0,
                    PositionY = 0
                };
                
                _messageHook = new HwndSource(parameters);
                _messageHook.AddHook(WndProc);

                // 注册屏幕状态通知 (Console Display State)
                _powerNotifyHandle = RegisterPowerSettingNotification(_messageHook.Handle, ref GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
                
                // 注册显示器电源通知 (Monitor Power On) - 作为备份
                _monitorNotifyHandle = RegisterPowerSettingNotification(_messageHook.Handle, ref GUID_MONITOR_POWER_ON, DEVICE_NOTIFY_WINDOW_HANDLE);
            }
            catch (Exception)
            {
                // Ignore initialization errors
            }
        }

        protected override void OnClosing(System.ComponentModel.CancelEventArgs e)
        {
            if (!_isExplicitExit)
            {
                e.Cancel = true;
                this.Hide();
            }
            base.OnClosing(e);
        }

        protected override void OnClosed(EventArgs e)
        {
            /*
            if (_notifyIcon != null)
            {
                _notifyIcon.Dispose();
                _notifyIcon = null;
            }
            */

            if (_powerNotifyHandle != IntPtr.Zero)
            {
                UnregisterPowerSettingNotification(_powerNotifyHandle);
                _powerNotifyHandle = IntPtr.Zero;
            }
            
            if (_monitorNotifyHandle != IntPtr.Zero)
            {
                UnregisterPowerSettingNotification(_monitorNotifyHandle);
                _monitorNotifyHandle = IntPtr.Zero;
            }
            
            if (_messageHook != null)
            {
                _messageHook.RemoveHook(WndProc);
                _messageHook.Dispose();
                _messageHook = null;
            }
            
            base.OnClosed(e);
        }

        private IntPtr WndProc(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam, ref bool handled)
        {
            if (msg == WM_POWERBROADCAST)
            {
                if (wParam.ToInt32() == PBT_POWERSETTINGCHANGE)
                {
                    try
                    {
                        // lParam 指向 POWERBROADCAST_SETTING 结构
                        // 结构: GUID(16) + DataLength(4) + Data(...)
                        
                        // 读取 GUID 确认是否是我们关心的
                        byte[] guidBytes = new byte[16];
                        Marshal.Copy(lParam, guidBytes, 0, 16);
                        Guid settingGuid = new Guid(guidBytes);

                        if (settingGuid == GUID_CONSOLE_DISPLAY_STATE || settingGuid == GUID_MONITOR_POWER_ON)
                        {
                            // Data Offset = 20
                            int monitorState = Marshal.ReadInt32(lParam, 20);
                            
                            // 0 = Off, 1 = On, 2 = Dimmed
                            bool isScreenOn = (monitorState == 1 || monitorState == 2);
                            UsbService.Instance.SetScreenState(isScreenOn);
                        }
                    }
                    catch
                    {
                        // Ignore errors during message processing
                    }
                }
            }
            return IntPtr.Zero;
        }

        private void Window_Loaded(object sender, RoutedEventArgs e)
        {
            // 首次加载时根据连接状态初始化显示
            if (!UsbService.Instance.IsConnected)
            {
                TxtBrightnessValue.Text = "--";
            }
            else
            {
                RefreshBrightness();
            }
        }

        private void Window_Deactivated(object sender, EventArgs e)
        {
            // 失去焦点时自动隐藏窗口
            this.Hide();
        }

        private void OnConnectionStatusChanged(bool isConnected)
        {
            Dispatcher.Invoke(() => UpdateStatus(isConnected));
        }

        private void UpdateStatus(bool isConnected)
        {
            if (isConnected)
            {
                TxtStatus.Text = _isEnglish ? "Device Connected" : "设备已连接";
                TxtStatus.Foreground = System.Windows.Media.Brushes.Green;
                SldBrightness.IsEnabled = true;
                
                // 立即读取一次亮度（防止显示旧值）
                RefreshBrightness();
            }
            else
            {
                TxtStatus.Text = _isEnglish ? "Disconnected - Searching..." : "未连接 - 正在搜索...";
                TxtStatus.Foreground = System.Windows.Media.Brushes.Gray;
                SldBrightness.IsEnabled = false;
                
                // 断开连接时，显示占位符
                TxtBrightnessValue.Text = "---";
            }
        }

        private async void RefreshBrightness()
        {
            if (!UsbService.Instance.IsConnected) return;

            _ignoreChanges = true;
            int current = await UsbService.Instance.GetBrightnessAsync();
            if (current >= 0)
            {
                SldBrightness.Value = current;
                UpdateBrightnessText(current);
            }
            _ignoreChanges = false;
        }

        private System.Diagnostics.Stopwatch _throttleWatch = new System.Diagnostics.Stopwatch();
        private const int THROTTLE_MS = 100; // 限制每 100ms 发送一次

        private async void SldBrightness_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
        {
            if (_ignoreChanges) return;

            int val = (int)e.NewValue;
            UpdateBrightnessText(val);

            // 节流发送逻辑
            if (!_throttleWatch.IsRunning || _throttleWatch.ElapsedMilliseconds > THROTTLE_MS)
            {
                _throttleWatch.Restart();
                await UsbService.Instance.SetBrightnessAsync(val);
            }
        }

        private async void SldBrightness_PreviewMouseUp(object sender, MouseButtonEventArgs e)
        {
            if (_ignoreChanges) return;
            
            // 松手时强制发送一次最终值，确保与界面同步
            int val = (int)SldBrightness.Value;
            await UsbService.Instance.SetBrightnessAsync(val);
        }

        private void UpdateBrightnessText(int val)
        {
            // 映射 10-255 到 0-100%
            int percent = (int)((val - 10.0) / (255.0 - 10.0) * 100);
            TxtBrightnessValue.Text = $"{percent}%";
        }

        private void BtnLang_Click(object sender, RoutedEventArgs e)
        {
            _isEnglish = !_isEnglish;
            ConfigHelper.WriteValue("Settings", "Language", _isEnglish ? "English" : "Chinese");
            UpdateLanguage();
        }

        private void UpdateLanguage()
        {
            if (_isEnglish)
            {
                TxtTitle.Text = "Screen Brightness";
                ChkAutoStart.Content = "Auto Start";
                TxtFooter.Text = "MakeCycle HID Brightness Control";
                UpdateStatus(UsbService.Instance.IsConnected);
            }
            else
            {
                TxtTitle.Text = "屏幕亮度";
                ChkAutoStart.Content = "开机自启";
                TxtFooter.Text = "MakeCycle HID 亮度控制";
                UpdateStatus(UsbService.Instance.IsConnected);
            }
        }

        private void CheckAutoStartStatus()
        {
            // 优先读取 INI 配置的期望状态
            string autoStartConfig = ConfigHelper.ReadValue("Settings", "AutoStart", "");
            bool shouldAutoStart = (autoStartConfig == "1" || autoStartConfig == "true");

            // 检查实际注册表状态
            bool isRegistrySet = false;
            try
            {
                using var key = Registry.CurrentUser.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Run", false);
                var val = key?.GetValue("HIDBrightnessControl");
                isRegistrySet = (val != null);
            }
            catch { }

            // 如果 INI 说要启动，但注册表没设置，则尝试修复注册表（并在 UI 上显示勾选）
            // 或者如果注册表已经设置了，UI 也勾选
            if (shouldAutoStart && !isRegistrySet)
            {
                // 尝试修复注册表
                SetAutoStart(true);
                ChkAutoStart.IsChecked = true;
            }
            else
            {
                ChkAutoStart.IsChecked = isRegistrySet;
                
                // 如果注册表有值，但 INI 没记录或记录为 false，同步更新 INI 为 true
                if (isRegistrySet && !shouldAutoStart)
                {
                    ConfigHelper.WriteValue("Settings", "AutoStart", "1");
                }
            }
        }

        private void ChkAutoStart_Checked(object sender, RoutedEventArgs e)
        {
            SetAutoStart(true);
        }

        private void ChkAutoStart_Unchecked(object sender, RoutedEventArgs e)
        {
            SetAutoStart(false);
        }

        private void SetAutoStart(bool enable)
        {
            // 保存配置到 INI
            ConfigHelper.WriteValue("Settings", "AutoStart", enable ? "1" : "0");

            try
            {
                using var key = Registry.CurrentUser.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Run", true);
                if (enable)
                {
                    string exePath = System.Diagnostics.Process.GetCurrentProcess().MainModule.FileName;
                    // 如果是 .dll (dotnet core)，可能需要处理 .exe 包装器
                    if (exePath.EndsWith(".dll")) exePath = exePath.Replace(".dll", ".exe");
                    
                    key.SetValue("HIDBrightnessControl", $"\"{exePath}\"");
                }
                else
                {
                    key.DeleteValue("HIDBrightnessControl", false);
                }
            }
            catch (Exception ex)
            {
                System.Windows.MessageBox.Show($"Setting AutoStart failed: {ex.Message}");
            }
        }
    }
}
