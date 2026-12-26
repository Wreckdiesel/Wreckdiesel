using System.Diagnostics;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Features;

public sealed class WindowsFeatureService
{
    private readonly ConfirmationGate _gate;

    public WindowsFeatureService(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public async Task<IReadOnlyList<WindowsFeature>> ListAsync(CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return Array.Empty<WindowsFeature>();
        }

        var output = await RunDismAsync(["/online", "/get-features", "/format:table"], cancellationToken).ConfigureAwait(false);
        return ParseFeatureTable(output.Output);
    }

    public async Task<OperationResult> SetEnabledAsync(
        WindowsFeature feature,
        bool enable,
        CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("Windows features");
        }

        var action = enable ? DestructiveAction.EnableWindowsFeature : DestructiveAction.DisableWindowsFeature;
        var verb = enable ? "Enable" : "Disable";
        var preview = new[]
        {
            $"Feature: {feature.Name}",
            $"Current state: {feature.State}",
            $"Requested state: {(enable ? "Enabled" : "Disabled")}",
            $"Command: dism.exe /online /{(enable ? "enable" : "disable")}-feature /featurename:{feature.Name} /norestart",
            "A reboot may be required after DISM finishes."
        };

        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                $"{verb} Windows feature",
                $"{verb} {feature.Name}? Review the preview before DISM changes the system.",
                preview,
                action),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var args = enable
            ? new[] { "/online", "/enable-feature", $"/featurename:{feature.Name}", "/norestart" }
            : new[] { "/online", "/disable-feature", $"/featurename:{feature.Name}", "/norestart" };

        var result = await RunDismAsync(args, cancellationToken).ConfigureAwait(false);
        var details = SplitLines(result.Output).Concat(SplitLines(result.Error)).ToList();
        return result.ExitCode == 0
            ? OperationResult.Ok($"{verb}d {feature.Name}. A reboot may be required.", details)
            : OperationResult.Fail($"DISM failed to {verb.ToLowerInvariant()} {feature.Name} (exit {result.ExitCode}).", details);
    }

    internal static IReadOnlyList<WindowsFeature> ParseFeatureTable(string output)
    {
        var features = new List<WindowsFeature>();
        foreach (var raw in output.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries))
        {
            var line = raw.Trim();
            if (line.Length == 0 ||
                line.StartsWith("Feature Name", StringComparison.OrdinalIgnoreCase) ||
                line.StartsWith("---", StringComparison.Ordinal) ||
                line.StartsWith("Deployment Image", StringComparison.OrdinalIgnoreCase) ||
                line.StartsWith("Version:", StringComparison.OrdinalIgnoreCase) ||
                line.StartsWith("Image Version", StringComparison.OrdinalIgnoreCase) ||
                line.StartsWith("The operation", StringComparison.OrdinalIgnoreCase))
            {
                continue;
            }

            var parts = line.Split('|', StringSplitOptions.TrimEntries | StringSplitOptions.RemoveEmptyEntries);
            if (parts.Length >= 2 && !parts[0].Contains(' '))
            {
                features.Add(new WindowsFeature(parts[0], parts[1]));
            }
        }

        return features.OrderBy(f => f.Name, StringComparer.OrdinalIgnoreCase).ToList();
    }

    private static async Task<(int ExitCode, string Output, string Error)> RunDismAsync(
        IEnumerable<string> arguments,
        CancellationToken cancellationToken)
    {
        var start = new ProcessStartInfo
        {
            FileName = "dism.exe",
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
            return (-1, string.Empty, "Could not start dism.exe.");
        }

        var stdout = await process.StandardOutput.ReadToEndAsync(cancellationToken).ConfigureAwait(false);
        var stderr = await process.StandardError.ReadToEndAsync(cancellationToken).ConfigureAwait(false);
        await process.WaitForExitAsync(cancellationToken).ConfigureAwait(false);
        return (process.ExitCode, stdout, stderr);
    }

    private static IEnumerable<string> SplitLines(string text) =>
        text.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries);
}
