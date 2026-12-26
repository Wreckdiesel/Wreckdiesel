using WinTool.Core.Registry;
using WinTool.Core.Safety;

namespace WinTool.Core.Tests;

internal sealed class ScriptedConfirmation : IConfirmationService
{
    private readonly bool _answer;
    public List<ConfirmationRequest> Requests { get; } = [];

    public ScriptedConfirmation(bool answer) => _answer = answer;

    public Task<bool> ConfirmAsync(ConfirmationRequest request, CancellationToken cancellationToken = default)
    {
        Requests.Add(request);
        return Task.FromResult(_answer);
    }
}

internal sealed class FakeInventory : IRegistryInventory
{
    public List<RegistryValueRecord> Uninstall { get; } = [];
    public List<RegistryValueRecord> Startup { get; } = [];
    public List<RegistryValueRecord> AppPaths { get; } = [];
    public List<RegistryValueRecord> SharedDlls { get; } = [];

    public IReadOnlyList<RegistryValueRecord> GetUninstallEntries() => Uninstall;
    public IReadOnlyList<RegistryValueRecord> GetStartupEntries() => Startup;
    public IReadOnlyList<RegistryValueRecord> GetAppPaths() => AppPaths;
    public IReadOnlyList<RegistryValueRecord> GetSharedDlls() => SharedDlls;
}

internal sealed class FakePaths : IPathProbe
{
    private readonly HashSet<string> _existing;

    public FakePaths(params string[] existing) =>
        _existing = new HashSet<string>(existing, StringComparer.OrdinalIgnoreCase);

    public bool Exists(string path) => _existing.Contains(path);
}

internal sealed class TempFolder : IDisposable
{
    public TempFolder()
    {
        Path = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "wintool-tests-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(Path);
    }

    public string Path { get; }

    public string Write(string relative, string contents)
    {
        var full = System.IO.Path.Combine(Path, relative);
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(full)!);
        File.WriteAllText(full, contents);
        return full;
    }

    public void Dispose()
    {
        try
        {
            if (Directory.Exists(Path))
            {
                Directory.Delete(Path, recursive: true);
            }
        }
        catch
        {
            // Best-effort cleanup.
        }
    }
}
