namespace WinTool.Core.Disk;

public sealed class JunkRoot
{
    public JunkRoot(string name, string path, string description)
    {
        Name = name;
        Path = path;
        Description = description;
    }

    public string Name { get; }
    public string Path { get; }
    public string Description { get; }
}

public sealed class JunkItem
{
    public JunkItem(string rootName, string path, long sizeBytes, bool isDirectory)
    {
        RootName = rootName;
        Path = path;
        SizeBytes = sizeBytes;
        IsDirectory = isDirectory;
    }

    public string RootName { get; }
    public string Path { get; }
    public long SizeBytes { get; }
    public bool IsDirectory { get; }
}

public sealed class JunkScanResult
{
    public JunkScanResult(IReadOnlyList<JunkItem> items, IReadOnlyList<string> skipped)
    {
        Items = items;
        Skipped = skipped;
        TotalBytes = items.Sum(i => i.SizeBytes);
    }

    public IReadOnlyList<JunkItem> Items { get; }
    public IReadOnlyList<string> Skipped { get; }
    public long TotalBytes { get; }
}

public sealed class DuplicateGroup
{
    public DuplicateGroup(string hash, long sizeBytes, IReadOnlyList<string> paths)
    {
        Hash = hash;
        SizeBytes = sizeBytes;
        Paths = paths;
    }

    public string Hash { get; }
    public long SizeBytes { get; }
    public IReadOnlyList<string> Paths { get; }
    public long WastedBytes => SizeBytes * Math.Max(0, Paths.Count - 1);
}

public sealed class OrganizeMove
{
    public OrganizeMove(string sourcePath, string destinationPath, string category)
    {
        SourcePath = sourcePath;
        DestinationPath = destinationPath;
        Category = category;
    }

    public string SourcePath { get; }
    public string DestinationPath { get; }
    public string Category { get; }
}

public sealed class LargeFileItem
{
    public LargeFileItem(string path, long sizeBytes, DateTime lastWriteUtc)
    {
        Path = path;
        SizeBytes = sizeBytes;
        LastWriteUtc = lastWriteUtc;
    }

    public string Path { get; }
    public long SizeBytes { get; }
    public DateTime LastWriteUtc { get; }
}

public sealed class VolumeTrimInfo
{
    public VolumeTrimInfo(string driveLetter, string label, string fileSystem, long totalBytes, long freeBytes, bool? isSolidState)
    {
        DriveLetter = driveLetter;
        Label = label;
        FileSystem = fileSystem;
        TotalBytes = totalBytes;
        FreeBytes = freeBytes;
        IsSolidState = isSolidState;
    }

    public string DriveLetter { get; }
    public string Label { get; }
    public string FileSystem { get; }
    public long TotalBytes { get; }
    public long FreeBytes { get; }
    public bool? IsSolidState { get; }
}
