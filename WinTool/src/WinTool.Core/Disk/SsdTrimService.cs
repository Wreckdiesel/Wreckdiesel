using System.Diagnostics;
using System.Management;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Disk;

public sealed class SsdTrimService
{
    private readonly ConfirmationGate _gate;

    public SsdTrimService(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public IReadOnlyList<VolumeTrimInfo> ListVolumes()
    {
        if (!RuntimePlatform.IsWindows)
        {
            return Array.Empty<VolumeTrimInfo>();
        }

        var ssdLetters = TryGetSolidStateDriveLetters();
        var volumes = new List<VolumeTrimInfo>();

        foreach (var drive in DriveInfo.GetDrives().Where(d => d.IsReady && d.DriveType == DriveType.Fixed))
        {
            var letter = drive.Name.TrimEnd('\\', '/');
            bool? isSsd = ssdLetters is null ? null : ssdLetters.Contains(letter.TrimEnd(':'));
            volumes.Add(new VolumeTrimInfo(
                letter,
                string.IsNullOrWhiteSpace(drive.VolumeLabel) ? "(no label)" : drive.VolumeLabel,
                drive.DriveFormat,
                drive.TotalSize,
                drive.AvailableFreeSpace,
                isSsd));
        }

        return volumes;
    }

    public async Task<OperationResult> TrimAsync(string driveLetter, CancellationToken cancellationToken = default)
    {
        if (!RuntimePlatform.IsWindows)
        {
            return OperationResult.WindowsOnly("SSD TRIM");
        }

        var letter = NormalizeDriveLetter(driveLetter);
        if (letter is null)
        {
            return OperationResult.Fail("Choose a drive letter such as C:.");
        }

        var preview = new[]
        {
            $"Volume: {letter}",
            "Command: Optimize-Volume -DriveLetter " + letter[0] + " -ReTrim",
            "TRIM tells the SSD which blocks are unused. It does not delete personal files.",
            "Administrator rights are required."
        };

        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "TRIM SSD",
                $"Send a TRIM / retrim command to {letter}? Review the preview before continuing.",
                preview,
                DestructiveAction.TrimSsd),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var start = new ProcessStartInfo
        {
            FileName = "powershell.exe",
            ArgumentList =
            {
                "-NoProfile",
                "-NonInteractive",
                "-Command",
                $"Optimize-Volume -DriveLetter {letter[0]} -ReTrim -Verbose"
            },
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
            CreateNoWindow = true
        };

        using var process = Process.Start(start);
        if (process is null)
        {
            return OperationResult.Fail("Could not start PowerShell to run TRIM.");
        }

        var stdout = await process.StandardOutput.ReadToEndAsync(cancellationToken).ConfigureAwait(false);
        var stderr = await process.StandardError.ReadToEndAsync(cancellationToken).ConfigureAwait(false);
        await process.WaitForExitAsync(cancellationToken).ConfigureAwait(false);

        var details = SplitLines(stdout).Concat(SplitLines(stderr)).ToList();
        return process.ExitCode == 0
            ? OperationResult.Ok($"TRIM completed for {letter}.", details)
            : OperationResult.Fail($"TRIM failed for {letter} (exit {process.ExitCode}).", details);
    }

    private static HashSet<string>? TryGetSolidStateDriveLetters()
    {
        try
        {
            var letters = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            using var diskSearcher = new ManagementObjectSearcher(
                @"root\Microsoft\Windows\Storage",
                "SELECT DeviceId, MediaType FROM MSFT_PhysicalDisk");

            var ssdDeviceIds = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (ManagementObject disk in diskSearcher.Get())
            {
                // MediaType 4 = SSD
                if (Convert.ToInt32(disk["MediaType"] ?? 0) == 4)
                {
                    ssdDeviceIds.Add(Convert.ToString(disk["DeviceId"]) ?? string.Empty);
                }
            }

            using var partitionSearcher = new ManagementObjectSearcher(
                @"root\Microsoft\Windows\Storage",
                "SELECT DiskNumber, DriveLetter FROM MSFT_Partition");

            foreach (ManagementObject partition in partitionSearcher.Get())
            {
                var driveLetter = Convert.ToString(partition["DriveLetter"]);
                var diskNumber = Convert.ToString(partition["DiskNumber"]);
                if (!string.IsNullOrWhiteSpace(driveLetter) &&
                    driveLetter != "\0" &&
                    diskNumber is not null &&
                    ssdDeviceIds.Contains(diskNumber))
                {
                    letters.Add(driveLetter);
                }
            }

            return letters;
        }
        catch
        {
            return null;
        }
    }

    private static string? NormalizeDriveLetter(string driveLetter)
    {
        if (string.IsNullOrWhiteSpace(driveLetter))
        {
            return null;
        }

        var trimmed = driveLetter.Trim().TrimEnd('\\', '/');
        if (trimmed.Length == 1 && char.IsLetter(trimmed[0]))
        {
            return char.ToUpperInvariant(trimmed[0]) + ":";
        }

        if (trimmed.Length >= 2 && char.IsLetter(trimmed[0]) && trimmed[1] == ':')
        {
            return char.ToUpperInvariant(trimmed[0]) + ":";
        }

        return null;
    }

    private static IEnumerable<string> SplitLines(string text) =>
        text.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries);
}
