using System.Runtime.InteropServices;
using System.Security.Principal;

namespace WinTool.Core.Platform;

public static class RuntimePlatform
{
    public static bool IsWindows => RuntimeInformation.IsOSPlatform(OSPlatform.Windows);

    public static bool IsAdministrator
    {
        get
        {
            if (!IsWindows)
            {
                return false;
            }

            try
            {
                using var identity = WindowsIdentity.GetCurrent();
                return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
            }
            catch
            {
                return false;
            }
        }
    }

    public static string BackupRoot
    {
        get
        {
            var root = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "WinTool",
                "Backups");
            Directory.CreateDirectory(root);
            return root;
        }
    }
}
