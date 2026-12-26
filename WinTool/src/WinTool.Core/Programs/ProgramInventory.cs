using Microsoft.Win32;
using WinTool.Core.Platform;

namespace WinTool.Core.Programs;

public sealed class ProgramInventory
{
    public IReadOnlyList<InstalledProgram> ListInstalled()
    {
        if (!RuntimePlatform.IsWindows)
        {
            return Array.Empty<InstalledProgram>();
        }

        var programs = new List<InstalledProgram>();
        Collect(Microsoft.Win32.Registry.LocalMachine, "HKLM", @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall", programs);
        Collect(Microsoft.Win32.Registry.LocalMachine, "HKLM", @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall", programs);
        Collect(Microsoft.Win32.Registry.CurrentUser, "HKCU", @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall", programs);

        return programs
            .GroupBy(p => p.DisplayName + "|" + p.Version, StringComparer.OrdinalIgnoreCase)
            .Select(g => g.First())
            .OrderBy(p => p.DisplayName, StringComparer.OrdinalIgnoreCase)
            .ToList();
    }

    private static void Collect(RegistryKey root, string hive, string path, List<InstalledProgram> programs)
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

                    var name = Convert.ToString(sub.GetValue("DisplayName"));
                    if (string.IsNullOrWhiteSpace(name))
                    {
                        continue;
                    }

                    var systemComponent = sub.GetValue("SystemComponent");
                    if (systemComponent is int flag && flag == 1)
                    {
                        continue;
                    }

                    long? size = null;
                    if (sub.GetValue("EstimatedSize") is int estimated)
                    {
                        size = estimated;
                    }

                    programs.Add(new InstalledProgram(
                        subName,
                        name,
                        Convert.ToString(sub.GetValue("Publisher")),
                        Convert.ToString(sub.GetValue("DisplayVersion")),
                        Convert.ToString(sub.GetValue("UninstallString")),
                        Convert.ToString(sub.GetValue("QuietUninstallString")),
                        hive,
                        path + "\\" + subName,
                        size));
                }
                catch
                {
                    // Skip unreadable uninstall entries.
                }
            }
        }
        catch
        {
            // Skip inaccessible uninstall roots.
        }
    }
}
