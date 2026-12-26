namespace WinTool.Core.Programs;

public sealed class InstalledProgram
{
    public InstalledProgram(
        string id,
        string displayName,
        string? publisher,
        string? version,
        string? uninstallString,
        string? quietUninstallString,
        string hive,
        string keyPath,
        long? estimatedSizeKb)
    {
        Id = id;
        DisplayName = displayName;
        Publisher = publisher;
        Version = version;
        UninstallString = uninstallString;
        QuietUninstallString = quietUninstallString;
        Hive = hive;
        KeyPath = keyPath;
        EstimatedSizeKb = estimatedSizeKb;
    }

    public string Id { get; }
    public string DisplayName { get; }
    public string? Publisher { get; }
    public string? Version { get; }
    public string? UninstallString { get; }
    public string? QuietUninstallString { get; }
    public string Hive { get; }
    public string KeyPath { get; }
    public long? EstimatedSizeKb { get; }

    public string? PreferredUninstallCommand =>
        string.IsNullOrWhiteSpace(UninstallString) ? QuietUninstallString : UninstallString;
}
