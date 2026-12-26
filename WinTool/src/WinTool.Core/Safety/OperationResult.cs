namespace WinTool.Core.Safety;

public sealed class OperationResult
{
    private OperationResult(bool succeeded, bool cancelled, bool requiresWindows, string message, IReadOnlyList<string> details)
    {
        Succeeded = succeeded;
        Cancelled = cancelled;
        RequiresWindows = requiresWindows;
        Message = message;
        Details = details;
    }

    public bool Succeeded { get; }
    public bool Cancelled { get; }
    public bool RequiresWindows { get; }
    public string Message { get; }
    public IReadOnlyList<string> Details { get; }

    public static OperationResult Ok(string message, IReadOnlyList<string>? details = null) =>
        new(true, false, false, message, details ?? Array.Empty<string>());

    public static OperationResult Fail(string message, IReadOnlyList<string>? details = null) =>
        new(false, false, false, message, details ?? Array.Empty<string>());

    public static OperationResult CreateCancelled(string message = "Cancelled. Nothing was changed.") =>
        new(false, true, false, message, Array.Empty<string>());

    public static OperationResult WindowsOnly(string feature) =>
        new(false, false, true, $"{feature} can only run on Windows.", Array.Empty<string>());
}
