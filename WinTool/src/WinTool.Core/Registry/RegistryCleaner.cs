using Microsoft.Win32;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Registry;

public sealed class RegistryCleaner
{
    private readonly ConfirmationGate _gate;
    private readonly RegistryBackup _backup;

    public RegistryCleaner(IConfirmationService confirmation, RegistryBackup backup)
    {
        _gate = new ConfirmationGate(confirmation);
        _backup = backup;
    }

    public async Task<OperationResult> CleanAsync(
        IReadOnlyList<RegistryIssue> issues,
        CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("Registry clean");
        }

        if (issues.Count == 0)
        {
            return OperationResult.Fail("No registry issues were selected.");
        }

        var preview = issues.Select(i => i.Display).ToList();
        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Clean registry leftovers",
                $"Remove {issues.Count} leftover registry entries? A .reg backup is created first. Review every item.",
                preview,
                DestructiveAction.RegistryClean),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var folder = _backup.CreateBackupFolder("registry-clean");
        var hiveBackup = await _backup.SaveHivesAsync(folder, cancellationToken).ConfigureAwait(false);
        var keyBackup = await _backup.ExportKeysAsync(issues, folder, cancellationToken).ConfigureAwait(false);
        if (!hiveBackup.Succeeded && !keyBackup.Succeeded)
        {
            return OperationResult.Fail(
                "Registry backup failed. Nothing was cleaned.",
                hiveBackup.Details.Concat(keyBackup.Details).ToList());
        }

        if (!keyBackup.Succeeded)
        {
            return OperationResult.Fail(
                "Key export backup failed. Nothing was cleaned. Hive backup status: " + hiveBackup.Message,
                keyBackup.Details);
        }

        var removed = 0;
        var errors = new List<string>();
        foreach (var issue in issues)
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                RemoveIssue(issue);
                removed++;
            }
            catch (Exception ex)
            {
                errors.Add($"{issue.Display}: {ex.Message}");
            }
        }

        var details = new List<string> { $"Backup folder: {folder}" };
        details.AddRange(errors);
        var message = $"Removed {removed} of {issues.Count} registry leftovers. Backup: {folder}";
        return errors.Count == 0 ? OperationResult.Ok(message, details) : OperationResult.Fail(message, details);
    }

    private static void RemoveIssue(RegistryIssue issue)
    {
        var root = issue.Record.Hive == RegistryHiveKind.CurrentUser ? Microsoft.Win32.Registry.CurrentUser : Microsoft.Win32.Registry.LocalMachine;

        if (issue.Record.Source == "Uninstall" || issue.Record.Source == "App Paths")
        {
            root.DeleteSubKeyTree(issue.Record.KeyPath, throwOnMissingSubKey: false);
            return;
        }

        using var key = root.OpenSubKey(issue.Record.KeyPath, writable: true)
            ?? throw new InvalidOperationException("Key could not be opened for writing.");
        key.DeleteValue(issue.Record.ValueName, throwOnMissingValue: false);
    }
}
