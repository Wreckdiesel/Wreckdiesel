using Microsoft.Win32;
using WinTool.Core.Platform;

namespace WinTool.Core.Registry;

public sealed class WindowsRegistryInventory : IRegistryInventory
{
    public IReadOnlyList<RegistryValueRecord> GetUninstallEntries()
    {
        EnsureWindows();
        var results = new List<RegistryValueRecord>();
        CollectUninstall(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall", results);
        CollectUninstall(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall", results);
        CollectUninstall(RegistryHiveKind.CurrentUser, Microsoft.Win32.Registry.CurrentUser, @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall", results);
        return results;
    }

    public IReadOnlyList<RegistryValueRecord> GetStartupEntries()
    {
        EnsureWindows();
        var results = new List<RegistryValueRecord>();
        CollectValues(RegistryHiveKind.CurrentUser, Microsoft.Win32.Registry.CurrentUser, @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run", "Startup", results);
        CollectValues(RegistryHiveKind.CurrentUser, Microsoft.Win32.Registry.CurrentUser, @"SOFTWARE\Microsoft\Windows\CurrentVersion\RunOnce", "Startup", results);
        CollectValues(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run", "Startup", results);
        CollectValues(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\Microsoft\Windows\CurrentVersion\RunOnce", "Startup", results);
        CollectValues(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Run", "Startup", results);
        return results;
    }

    public IReadOnlyList<RegistryValueRecord> GetAppPaths()
    {
        EnsureWindows();
        var results = new List<RegistryValueRecord>();
        CollectDefaultValues(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths", "App Paths", results);
        return results;
    }

    public IReadOnlyList<RegistryValueRecord> GetSharedDlls()
    {
        EnsureWindows();
        var results = new List<RegistryValueRecord>();
        CollectValues(RegistryHiveKind.LocalMachine, Microsoft.Win32.Registry.LocalMachine, @"SOFTWARE\Microsoft\Windows\CurrentVersion\SharedDLLs", "SharedDLLs", results, useNameAsData: true);
        return results;
    }

    private static void CollectUninstall(RegistryHiveKind hive, RegistryKey root, string path, List<RegistryValueRecord> results)
    {
        try
        {
            using var key = root.OpenSubKey(path);
            if (key is null)
            {
                return;
            }

            foreach (var subName in key.GetSubKeyNames())
            {
                try
                {
                    using var sub = key.OpenSubKey(subName);
                    if (sub is null)
                    {
                        continue;
                    }

                    var location = Convert.ToString(sub.GetValue("InstallLocation"));
                    var icon = Convert.ToString(sub.GetValue("DisplayIcon"));
                    var display = Convert.ToString(sub.GetValue("DisplayName")) ?? subName;
                    var data = !string.IsNullOrWhiteSpace(location) ? location : icon;
                    if (string.IsNullOrWhiteSpace(data))
                    {
                        continue;
                    }

                    results.Add(new RegistryValueRecord(hive, path + "\\" + subName, display, data, "Uninstall"));
                }
                catch
                {
                    // Skip keys we cannot read.
                }
            }
        }
        catch
        {
            // Skip inaccessible uninstall roots.
        }
    }

    private static void CollectValues(
        RegistryHiveKind hive,
        RegistryKey root,
        string path,
        string source,
        List<RegistryValueRecord> results,
        bool useNameAsData = false)
    {
        try
        {
            using var key = root.OpenSubKey(path);
            if (key is null)
            {
                return;
            }

            foreach (var name in key.GetValueNames())
            {
                var data = useNameAsData ? name : Convert.ToString(key.GetValue(name)) ?? string.Empty;
                results.Add(new RegistryValueRecord(hive, path, name, data, source));
            }
        }
        catch
        {
            // Skip inaccessible keys.
        }
    }

    private static void CollectDefaultValues(
        RegistryHiveKind hive,
        RegistryKey root,
        string path,
        string source,
        List<RegistryValueRecord> results)
    {
        try
        {
            using var key = root.OpenSubKey(path);
            if (key is null)
            {
                return;
            }

            foreach (var subName in key.GetSubKeyNames())
            {
                try
                {
                    using var sub = key.OpenSubKey(subName);
                    var data = Convert.ToString(sub?.GetValue(null)) ?? string.Empty;
                    if (!string.IsNullOrWhiteSpace(data))
                    {
                        results.Add(new RegistryValueRecord(hive, path + "\\" + subName, "(Default)", data, source));
                    }
                }
                catch
                {
                    // Skip unreadable app path keys.
                }
            }
        }
        catch
        {
            // Skip inaccessible App Paths root.
        }
    }

    private static void EnsureWindows()
    {
        if (!RuntimePlatform.IsWindows)
        {
            throw new PlatformNotSupportedException("Registry inventory requires Windows.");
        }
    }
}
