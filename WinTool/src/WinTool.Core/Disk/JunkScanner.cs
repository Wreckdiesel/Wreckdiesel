using WinTool.Core.Platform;

namespace WinTool.Core.Disk;

public sealed class JunkScanner
{
    public IReadOnlyList<JunkRoot> GetDefaultRoots()
    {
        if (!RuntimePlatform.IsWindows)
        {
            return Array.Empty<JunkRoot>();
        }

        var windows = Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        var localAppData = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        var programData = Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData);
        var roots = new List<JunkRoot>();

        AddIfExists(roots, "User temp", Path.GetTempPath(), "Temporary files for the current user.");
        AddIfExists(roots, "Windows temp", Path.Combine(windows, "Temp"), "Temporary files used by Windows.");
        AddIfExists(roots, "Local app temp", Path.Combine(localAppData, "Temp"), "Per-user application temp folder.");
        AddIfExists(roots, "Internet cache", Path.Combine(localAppData, "Microsoft", "Windows", "INetCache"), "WinINet / IE cache files.");
        AddIfExists(roots, "Thumbnail cache", Path.Combine(localAppData, "Microsoft", "Windows", "Explorer"), "Explorer thumbnail databases.");
        AddIfExists(roots, "Crash dumps", Path.Combine(localAppData, "CrashDumps"), "Application crash dump files.");
        AddIfExists(roots, "Windows Error Reporting", Path.Combine(programData, "Microsoft", "Windows", "WER"), "Queued Windows error reports.");
        AddIfExists(roots, "Windows Update downloads", Path.Combine(windows, "SoftwareDistribution", "Download"), "Leftover Windows Update packages.");
        AddRecycleBinRoots(roots);

        return roots;
    }

    public Task<JunkScanResult> ScanAsync(
        IEnumerable<JunkRoot> roots,
        IProgress<string>? progress = null,
        CancellationToken cancellationToken = default)
    {
        return Task.Run(() => Scan(roots, progress, cancellationToken), cancellationToken);
    }

    private static JunkScanResult Scan(
        IEnumerable<JunkRoot> roots,
        IProgress<string>? progress,
        CancellationToken cancellationToken)
    {
        var items = new List<JunkItem>();
        var skipped = new List<string>();

        foreach (var root in roots)
        {
            cancellationToken.ThrowIfCancellationRequested();
            progress?.Report($"Scanning {root.Name}...");

            if (!Directory.Exists(root.Path))
            {
                skipped.Add($"{root.Name}: folder not found ({root.Path})");
                continue;
            }

            try
            {
                foreach (var file in Directory.EnumerateFiles(root.Path, "*", SearchOption.AllDirectories))
                {
                    cancellationToken.ThrowIfCancellationRequested();

                    if (root.Name == "Thumbnail cache" &&
                        !Path.GetFileName(file).StartsWith("thumbcache_", StringComparison.OrdinalIgnoreCase))
                    {
                        continue;
                    }

                    try
                    {
                        var info = new FileInfo(file);
                        if (!info.Exists)
                        {
                            continue;
                        }

                        items.Add(new JunkItem(root.Name, info.FullName, info.Length, isDirectory: false));
                    }
                    catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                    {
                        skipped.Add($"{file}: {ex.Message}");
                    }
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                skipped.Add($"{root.Name}: {ex.Message}");
            }
        }

        return new JunkScanResult(items, skipped);
    }

    private static void AddIfExists(List<JunkRoot> roots, string name, string path, string description)
    {
        if (!string.IsNullOrWhiteSpace(path) && Directory.Exists(path))
        {
            roots.Add(new JunkRoot(name, path, description));
        }
    }

    private static void AddRecycleBinRoots(List<JunkRoot> roots)
    {
        foreach (var drive in DriveInfo.GetDrives().Where(d => d.IsReady && d.DriveType == DriveType.Fixed))
        {
            var recycle = Path.Combine(drive.RootDirectory.FullName, "$Recycle.Bin");
            AddIfExists(roots, $"Recycle Bin ({drive.Name.TrimEnd('\\')})", recycle, "Files currently in the Recycle Bin.");
        }
    }
}
