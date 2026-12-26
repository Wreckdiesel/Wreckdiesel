namespace WinTool.Core.Features;

public sealed class WindowsFeature
{
    public WindowsFeature(string name, string state)
    {
        Name = name;
        State = state;
    }

    public string Name { get; }
    public string State { get; }
    public bool IsEnabled => State.Contains("Enabled", StringComparison.OrdinalIgnoreCase);
}
