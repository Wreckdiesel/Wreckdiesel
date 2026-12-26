namespace WinTool.Core.Safety;

public sealed class ConfirmationRequest
{
    public ConfirmationRequest(
        string title,
        string summary,
        IReadOnlyList<string> previewItems,
        DestructiveAction action,
        bool isUserFileDeletion = false)
    {
        Title = title;
        Summary = summary;
        PreviewItems = previewItems;
        Action = action;
        IsUserFileDeletion = isUserFileDeletion;
    }

    public string Title { get; }
    public string Summary { get; }
    public IReadOnlyList<string> PreviewItems { get; }
    public DestructiveAction Action { get; }
    public bool IsUserFileDeletion { get; }
}
