using WinTool.Core.Platform;

namespace WinTool.Core.Registry;

public sealed class RegistryScanner
{
    private readonly IRegistryInventory _inventory;
    private readonly IPathProbe _paths;

    public RegistryScanner(IRegistryInventory inventory, IPathProbe paths)
    {
        _inventory = inventory;
        _paths = paths;
    }

    public IReadOnlyList<RegistryIssue> Scan()
    {
        if (!RuntimePlatform.IsWindows && _inventory is WindowsRegistryInventory)
        {
            return Array.Empty<RegistryIssue>();
        }

        var issues = new List<RegistryIssue>();
        issues.AddRange(FindMissing(_inventory.GetUninstallEntries(), "Install path or icon target is missing"));
        issues.AddRange(FindMissing(_inventory.GetStartupEntries(), "Startup target is missing"));
        issues.AddRange(FindMissing(_inventory.GetAppPaths(), "App Paths target is missing"));
        issues.AddRange(FindMissing(_inventory.GetSharedDlls(), "Shared DLL file is missing"));
        return issues;
    }

    private IEnumerable<RegistryIssue> FindMissing(IEnumerable<RegistryValueRecord> records, string reason)
    {
        foreach (var record in records)
        {
            var path = RegistryPathParser.ExtractPath(record.ValueData) ?? record.ValueData;
            if (string.IsNullOrWhiteSpace(path))
            {
                continue;
            }

            // SharedDLLs store the file path in the value name.
            if (record.Source == "SharedDLLs")
            {
                path = record.ValueName;
            }

            if (LooksLikeFilesystemPath(path) && !_paths.Exists(path))
            {
                yield return new RegistryIssue(record, reason, path);
            }
        }
    }

    private static bool LooksLikeFilesystemPath(string path) =>
        path.Length >= 3 && char.IsLetter(path[0]) && path[1] == ':' && (path[2] == '\\' || path[2] == '/');
}
