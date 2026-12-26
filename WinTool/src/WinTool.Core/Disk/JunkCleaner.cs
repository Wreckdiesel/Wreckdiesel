using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Disk;

public sealed class JunkCleaner
{
    private readonly ConfirmationGate _gate;

    public JunkCleaner(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public async Task<OperationResult> CleanAsync(
        IReadOnlyList<JunkItem> items,
        IReadOnlyList<JunkRoot> allowedRoots,
        CancellationToken cancellationToken = default)
    {
        if (items.Count == 0)
        {
            return OperationResult.Fail("No junk files were selected.");
        }

        var allowed = allowedRoots.Select(r => r.Path).ToList();
        var safeItems = items.Where(i => PathSafety.IsUnderAnyRoot(i.Path, allowed)).ToList();
        if (safeItems.Count == 0)
        {
            return OperationResult.Fail("Selected files are outside the scanned junk folders.");
        }

        var preview = safeItems
            .Take(200)
            .Select(i => $"{i.Path} ({ByteFormatter.Format(i.SizeBytes)})")
            .ToList();
        if (safeItems.Count > 200)
        {
            preview.Add($"... and {safeItems.Count - 200} more files");
        }

        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Delete junk files",
                $"Delete {safeItems.Count} junk files totaling {ByteFormatter.Format(safeItems.Sum(i => i.SizeBytes))}? This cannot be undone.",
                preview,
                DestructiveAction.DeleteFiles),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var deleted = 0;
        var errors = new List<string>();
        foreach (var item in safeItems)
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                if (File.Exists(item.Path))
                {
                    File.SetAttributes(item.Path, FileAttributes.Normal);
                    File.Delete(item.Path);
                    deleted++;
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                errors.Add($"{item.Path}: {ex.Message}");
            }
        }

        var message = $"Deleted {deleted} of {safeItems.Count} junk files.";
        return errors.Count == 0 ? OperationResult.Ok(message) : OperationResult.Fail(message, errors);
    }
}
