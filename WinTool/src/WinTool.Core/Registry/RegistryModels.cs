namespace WinTool.Core.Registry;

public enum RegistryHiveKind
{
    CurrentUser,
    LocalMachine
}

public sealed class RegistryValueRecord
{
    public RegistryValueRecord(RegistryHiveKind hive, string keyPath, string valueName, string valueData, string source)
    {
        Hive = hive;
        KeyPath = keyPath;
        ValueName = valueName;
        ValueData = valueData;
        Source = source;
    }

    public RegistryHiveKind Hive { get; }
    public string KeyPath { get; }
    public string ValueName { get; }
    public string ValueData { get; }
    public string Source { get; }
}

public sealed class RegistryIssue
{
    public RegistryIssue(RegistryValueRecord record, string reason, string missingPath)
    {
        Record = record;
        Reason = reason;
        MissingPath = missingPath;
    }

    public RegistryValueRecord Record { get; }
    public string Reason { get; }
    public string MissingPath { get; }

    public string Display =>
        $"{Record.Hive}\\{Record.KeyPath} [{Record.ValueName}] — {Reason} ({MissingPath})";
}

public sealed class RegistryHiveSize
{
    public RegistryHiveSize(string name, string path, long sizeBytes)
    {
        Name = name;
        Path = path;
        SizeBytes = sizeBytes;
    }

    public string Name { get; }
    public string Path { get; }
    public long SizeBytes { get; }
}

public interface IRegistryInventory
{
    IReadOnlyList<RegistryValueRecord> GetUninstallEntries();
    IReadOnlyList<RegistryValueRecord> GetStartupEntries();
    IReadOnlyList<RegistryValueRecord> GetAppPaths();
    IReadOnlyList<RegistryValueRecord> GetSharedDlls();
}

public interface IPathProbe
{
    bool Exists(string path);
}
