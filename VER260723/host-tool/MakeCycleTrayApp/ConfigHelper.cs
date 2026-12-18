using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace HIDBrightnessControl
{
    public static class ConfigHelper
    {
        private static string ConfigPath => Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "config.ini");

        [DllImport("kernel32", CharSet = CharSet.Unicode)]
        private static extern long WritePrivateProfileString(string section, string key, string val, string filePath);

        [DllImport("kernel32", CharSet = CharSet.Unicode)]
        private static extern int GetPrivateProfileString(string section, string key, string def, StringBuilder retVal, int size, string filePath);

        public static void WriteValue(string section, string key, string value)
        {
            try
            {
                WritePrivateProfileString(section, key, value, ConfigPath);
            }
            catch (Exception)
            {
                // Ignore write errors
            }
        }

        public static string ReadValue(string section, string key, string defaultValue = "")
        {
            try
            {
                StringBuilder sb = new StringBuilder(255);
                GetPrivateProfileString(section, key, defaultValue, sb, 255, ConfigPath);
                return sb.ToString();
            }
            catch (Exception)
            {
                return defaultValue;
            }
        }
    }
}
