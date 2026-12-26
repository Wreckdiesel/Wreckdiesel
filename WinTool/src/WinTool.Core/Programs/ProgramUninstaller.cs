using System.Diagnostics;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Programs;

public sealed class ProgramUninstaller
{
    private readonly ConfirmationGate _gate;

    public ProgramUninstaller(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public async Task<OperationResult> UninstallAsync(InstalledProgram program, CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("Program uninstall");
        }

        var command = program.PreferredUninstallCommand;
        if (string.IsNullOrWhiteSpace(command))
        {
            return OperationResult.Fail($"{program.DisplayName} does not expose an uninstall command.");
        }

        var preview = new List<string>
        {
            $"Program: {program.DisplayName}",
            $"Publisher: {program.Publisher ?? "(unknown)"}",
            $"Version: {program.Version ?? "(unknown)"}",
            $"Registry: {program.Hive}\\{program.KeyPath}",
            $"Uninstall command: {command}",
            "WinTool starts the program's own uninstaller. It does not silently force removal."
        };

        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Uninstall program",
                $"Uninstall {program.DisplayName}? The vendor uninstaller will start after you confirm.",
                preview,
                DestructiveAction.UninstallProgram),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        try
        {
            var start = new ProcessStartInfo
            {
                FileName = "cmd.exe",
                Arguments = "/c " + command,
                UseShellExecute = false,
                CreateNoWindow = false
            };
            using var process = Process.Start(start);
            if (process is null)
            {
                return OperationResult.Fail("Could not start the uninstaller.");
            }

            return OperationResult.Ok($"Started the uninstaller for {program.DisplayName}. Follow any prompts from that program.");
        }
        catch (Exception ex)
        {
            return OperationResult.Fail($"Could not start the uninstaller: {ex.Message}");
        }
    }
}
