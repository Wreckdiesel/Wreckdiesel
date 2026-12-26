using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Disk;

public sealed class DuplicateCleaner
{
    private readonly ConfirmationGate _gate;

    public DuplicateCleaner(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public async Task<OperationResult> DeleteCopiesAsync(
        IReadOnlyList<DuplicateGroup> groups,
        IReadOnlyList<string> pathsToDelete,
        CancellationToken cancellationToken = default)
    {
        if (pathsToDelete.Count == 0)
        {
            return OperationResult.Fail("No duplicate copies were selected.");
        }

        var planned = new List<string>();
        foreach (var group in groups)
        {
            var selected = group.Paths.Where(p => pathsToDelete.Contains(p, StringComparer.OrdinalIgnoreCase)).ToList();
            if (selected.Count == 0)
            {
                continue;
            }

            if (selected.Count >= group.Paths.Count)
            {
                return OperationResult.Fail($"Refusing to delete every copy of a duplicate group. Keep at least one file ({group.Paths[0]}).");
            }

            planned.AddRange(selected);
        }

        if (planned.Count == 0)
        {
            return OperationResult.Fail("Selected paths did not match the duplicate scan.");
        }

        var preview = planned.Select(p => p).ToList();
        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Delete duplicate files",
                $"Delete {planned.Count} duplicate copies? At least one file from each group will be kept. This removes user files.",
                preview,
                DestructiveAction.DeleteFiles,
                isUserFileDeletion: true),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var deleted = 0;
        var errors = new List<string>();
        foreach (var path in planned)
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                if (File.Exists(path))
                {
                    File.Delete(path);
                    deleted++;
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                errors.Add($"{path}: {ex.Message}");
            }
        }

        var message = $"Deleted {deleted} of {planned.Count} duplicate files.";
        return errors.Count == 0 ? OperationResult.Ok(message) : OperationResult.Fail(message, errors);
    }
}
