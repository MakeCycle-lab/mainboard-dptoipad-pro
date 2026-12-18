using System;
using System.Drawing;
using System.Windows;
using System.Windows.Forms;
using Application = System.Windows.Application;

namespace HIDBrightnessControl
{
    public partial class App : Application
    {
        private NotifyIcon _notifyIcon;
        private MainWindow _mainWindow;
        private Mutex _mutex;

        protected override void OnStartup(StartupEventArgs e)
        {
            const string appName = "HIDBrightnessControl_Unique_ID";
            bool createdNew;

            _mutex = new Mutex(true, appName, out createdNew);

            if (!createdNew)
            {
                System.Windows.MessageBox.Show("程序已经在运行中 (Application is already running)", "HID Brightness Control", MessageBoxButton.OK, MessageBoxImage.Information);
                Current.Shutdown();
                return;
            }

            base.OnStartup(e);

            _mainWindow = new MainWindow();
            
            _notifyIcon = new NotifyIcon
            {
                Icon = System.Drawing.Icon.ExtractAssociatedIcon(System.Diagnostics.Process.GetCurrentProcess().MainModule.FileName),
                Text = "HID Brightness Control",
                Visible = true
            };
            
            // 左键点击事件
            _notifyIcon.MouseClick += NotifyIcon_MouseClick;

            // 右键菜单
            var contextMenu = new ContextMenuStrip();
            contextMenu.Items.Add("Exit", null, (s, args) => {
                _mainWindow.ForceClose();
                Shutdown();
            });
            _notifyIcon.ContextMenuStrip = contextMenu;

            // 启动后台 USB 服务
            var service = UsbService.Instance; 
        }

        private void NotifyIcon_MouseClick(object sender, MouseEventArgs e)
        {
            if (e.Button == MouseButtons.Left)
            {
                if (_mainWindow.IsVisible)
                {
                    _mainWindow.Hide();
                }
                else
                {
                    // 计算显示位置
                    // 注意：System.Windows.Forms.Cursor.Position 返回的是物理像素
                    // WPF 的 Window.Left/Top 使用的是逻辑像素 (DIPs)
                    // 需要进行 DPI 缩放转换，否则在高分屏上窗口可能显示在屏幕外
                    
                    double dpiScale = 1.0;
                    using (System.Drawing.Graphics g = System.Drawing.Graphics.FromHwnd(IntPtr.Zero))
                    {
                        dpiScale = g.DpiX / 96.0;
                    }

                    var mouseX = System.Windows.Forms.Cursor.Position.X / dpiScale;
                    var mouseY = System.Windows.Forms.Cursor.Position.Y / dpiScale;
                    
                    // 获取窗口尺寸，如果未显示过可能为 NaN，给个默认值
                    double w = double.IsNaN(_mainWindow.Width) ? 300 : _mainWindow.Width;
                    double h = double.IsNaN(_mainWindow.Height) ? 175 : _mainWindow.Height;
                    // 如果 ActualWidth 有值（窗口已加载过），优先使用 ActualWidth
                    if (_mainWindow.ActualWidth > 0) w = _mainWindow.ActualWidth;
                    if (_mainWindow.ActualHeight > 0) h = _mainWindow.ActualHeight;

                    // 将窗口定位在鼠标附近，稍微向上偏移以避免遮挡任务栏
                    _mainWindow.Left = mouseX - (w / 2);
                    _mainWindow.Top = mouseY - h - 10;
                    
                    // 简单的边界检查（防止超出左上角）
                    // 更完善的做法是检查 SystemParameters.WorkArea
                    if (_mainWindow.Left < 0) _mainWindow.Left = 0;
                    if (_mainWindow.Top < 0) _mainWindow.Top = 0;
                    
                    // 确保不超出屏幕右侧和底部
                    double screenWidth = SystemParameters.PrimaryScreenWidth;
                    double screenHeight = SystemParameters.PrimaryScreenHeight;
                    
                    if (_mainWindow.Left + w > screenWidth) _mainWindow.Left = screenWidth - w;
                    if (_mainWindow.Top + h > screenHeight) _mainWindow.Top = screenHeight - h;

                    _mainWindow.Show();
                    _mainWindow.Activate();
                }
            }
        }

        protected override void OnExit(ExitEventArgs e)
        {
            _notifyIcon?.Dispose();
            base.OnExit(e);
        }
    }
}
