using System.Diagnostics;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Registry;

public sealed class RegistryBackup
{
    public string CreateBackupFolder(string purpose)
    {
        var folder = Path.Combine(
            RuntimePlatform.BackupRoot,
            $"{DateTime.Now:yyyyMMdd-HHmmss}-{purpose}");
        Directory.CreateDirectory(folder);
        return folder;
    }

    public async Task<OperationResult> ExportKeysAsync(
        IEnumerable<RegistryIssue> issues,
        string backupFolder,
        CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("Registry backup");
        }

        Directory.CreateDirectory(backupFolder);
        var exported = new List<string>();
        var errors = new List<string>();
        var index = 0;

        foreach (var key in issues
                     .Select(i => $"{HivePrefix(i.Record.Hive)}\\{i.Record.KeyPath}")
                     .Distinct(StringComparer.OrdinalIgnoreCase))
        {
            cancellationToken.ThrowIfCancellationRequested();
            index++;
            var file = Path.Combine(backupFolder, $"key-{index:000}.reg");
            var result = await RunRegAsync(["export", key, file, "/y"], cancellationToken).ConfigureAwait(false);
            if (result.ExitCode == 0 && File.Exists(file))
            {
                exported.Add(file);
            }
            else
            {
                errors.Add($"{key}: {result.Error}");
            }
        }

        if (exported.Count == 0)
        {
            return OperationResult.Fail("Registry backup failed. No keys were exported.", errors);
        }

        var message = $"Backed up {exported.Count} registry keys to {backupFolder}.";
        return errors.Count == 0 ? OperationResult.Ok(message, exported) : OperationResult.Fail(message, errors);
    }

    public async Task<OperationResult> SaveHivesAsync(string backupFolder, CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("Registry hive backup");
        }

        Directory.CreateDirectory(backupFolder);
        var hives = new (string Key, string File)[]
        {
            (@"HKLM\SOFTWARE", "HKLM-SOFTWARE.hiv"),
            (@"HKLM\SYSTEM", "HKLM-SYSTEM.hiv"),
            (@"HKCU\SOFTWARE", "HKCU-SOFTWARE.hiv")
        };

        var saved = new List<string>();
        var errors = new List<string>();
        foreach (var hive in hives)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var file = Path.Combine(backupFolder, hive.File);
            var result = await RunRegAsync(["save", hive.Key, file, "/y"], cancellationToken).ConfigureAwait(false);
            if (result.ExitCode == 0 && File.Exists(file))
            {
                saved.Add(file);
            }
            else
            {
                errors.Add($"{hive.Key}: {result.Error}");
            }
        }

        if (saved.Count == 0)
        {
            return OperationResult.Fail("Hive backup failed. Compact and clean will not continue.", errors);
        }

        return OperationResult.Ok($"Saved {saved.Count} hive backups to {backupFolder}.", saved);
    }

    public IReadOnlyList<RegistryHiveSize> MeasureLiveHives()
    {
        if (!RuntimePlatform.IsWindows)
        {
            return Array.Empty<RegistryHiveSize>();
        }

        var config = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System), "config");
        var names = new[] { "SOFTWARE", "SYSTEM", "SAM", "SECURITY", "DEFAULT" };
        var sizes = new List<RegistryHiveSize>();
        foreach (var name in names)
        {
            var path = Path.Combine(config, name);
            if (File.Exists(path))
            {
                sizes.Add(new RegistryHiveSize(name, path, new FileInfo(path).Length));
            }
        }

        return sizes;
    }

    private static string HivePrefix(RegistryHiveKind hive) =>
        hive == RegistryHiveKind.CurrentUser ? "HKCU" : "HKLM";

    internal static async Task<(int ExitCode, string Output, string Error)> RunRegAsync(
        IEnumerable<string> arguments,
        CancellationToken cancellationToken)
    {
        var start = new ProcessStartInfo
        {
            FileName = "reg.exe",
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
            CreateNoWindow = true
        };
        foreach (var argument in arguments)
        {
            start.ArgumentList.Add(argument);
        }

        using var process = Process.Start(start);
        if (process is null)
        {
            return (-1, string.Empty, "Could not start reg.exe.");
        }

        var stdout = await process.StandardOutput.ReadToEndAsync(cancellationToken).ConfigureAwait(false);
        var stderr = await process.StandardError.ReadToEndAsync(cancellationToken).ConfigureAwait(false);
        await process.WaitForExitAsync(cancellationToken).ConfigureAwait(false);
        return (process.ExitCode, stdout, string.IsNullOrWhiteSpace(stderr) ? stdout : stderr);
    }
}
