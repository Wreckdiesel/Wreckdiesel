using System.Runtime.InteropServices;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Registry;

/// <summary>
/// Creates hive backups, then writes compacted copies with REG_LATEST_FORMAT.
/// Live hive replacement is intentionally not automatic: applying compacted
/// SYSTEM/SOFTWARE hives can prevent Windows from booting if a copy is incomplete.
/// </summary>
public sealed class RegistryCompactor
{
    private const int RegLatestFormat = 2;
    private readonly ConfirmationGate _gate;
    private readonly RegistryBackup _backup;

    public RegistryCompactor(IConfirmationService confirmation, RegistryBackup backup)
    {
        _gate = new ConfirmationGate(confirmation);
        _backup = backup;
    }

    public async Task<OperationResult> CompactAsync(CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("Registry compact");
        }

        var liveSizes = _backup.MeasureLiveHives();
        var preview = new List<string>
        {
            "A full hive backup is created before any compact copy is written.",
            "This version writes compacted hive copies. It does not replace live SYSTEM or SOFTWARE hives.",
            "Replacing live hives requires a later Windows-verified step and a reboot."
        };
        preview.AddRange(liveSizes.Select(h => $"Live {h.Name}: {ByteFormatter.Format(h.SizeBytes)} ({h.Path})"));

        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Compact registry",
                "Back up registry hives and write compacted copies? Live hives stay in place.",
                preview,
                DestructiveAction.RegistryCompact),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var folder = _backup.CreateBackupFolder("registry-compact");
        var backup = await _backup.SaveHivesAsync(folder, cancellationToken).ConfigureAwait(false);
        if (!backup.Succeeded)
        {
            return OperationResult.Fail("Hive backup failed. Compact was not started.", backup.Details);
        }

        var compactFolder = Path.Combine(folder, "compacted");
        Directory.CreateDirectory(compactFolder);
        var details = new List<string> { $"Backup folder: {folder}" };
        var errors = new List<string>();

        TryCompactHive(Microsoft.Win32.Registry.LocalMachine, "SOFTWARE", Path.Combine(compactFolder, "HKLM-SOFTWARE.compact.hiv"), details, errors);
        TryCompactHive(Microsoft.Win32.Registry.LocalMachine, "SYSTEM", Path.Combine(compactFolder, "HKLM-SYSTEM.compact.hiv"), details, errors);
        TryCompactHive(Microsoft.Win32.Registry.CurrentUser, "SOFTWARE", Path.Combine(compactFolder, "HKCU-SOFTWARE.compact.hiv"), details, errors);

        if (details.Count <= 1)
        {
            return OperationResult.Fail("Could not write compacted hive copies.", errors);
        }

        var message = $"Backup completed and compacted copies were written to {compactFolder}. Live hives were not replaced.";
        return errors.Count == 0 ? OperationResult.Ok(message, details) : OperationResult.Fail(message, details.Concat(errors).ToList());
    }

    private static void TryCompactHive(
        RegistryKey root,
        string subKey,
        string destination,
        List<string> details,
        List<string> errors)
    {
        try
        {
            if (File.Exists(destination))
            {
                File.Delete(destination);
            }

            using var key = root.OpenSubKey(subKey, writable: false)
                ?? throw new InvalidOperationException($"Could not open {subKey}.");
            var status = RegSaveKeyEx(key.Handle, destination, IntPtr.Zero, RegLatestFormat);
            if (status != 0)
            {
                errors.Add($"{subKey}: RegSaveKeyEx failed with status {status}.");
                return;
            }

            var size = new FileInfo(destination).Length;
            details.Add($"Compacted {subKey}: {ByteFormatter.Format(size)} -> {destination}");
        }
        catch (Exception ex)
        {
            errors.Add($"{subKey}: {ex.Message}");
        }
    }

    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern int RegSaveKeyEx(
        SafeRegistryHandle hKey,
        string lpFile,
        IntPtr lpSecurityAttributes,
        int flags);
}
