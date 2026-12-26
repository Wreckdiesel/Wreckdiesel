using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.Core.Disk;

public sealed class LargeFileFinder
{
    private readonly ConfirmationGate _gate;

    public LargeFileFinder(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public Task<IReadOnlyList<LargeFileItem>> FindAsync(
        string folder,
        long minimumBytes,
        int maxResults = 200,
        IProgress<string>? progress = null,
        CancellationToken cancellationToken = default)
    {
        return Task.Run(() => Find(folder, minimumBytes, maxResults, progress, cancellationToken), cancellationToken);
    }

    public async Task<OperationResult> DeleteAsync(
        IReadOnlyList<LargeFileItem> items,
        CancellationToken cancellationToken = default)
    {
        if (items.Count == 0)
        {
            return OperationResult.Fail("No large files were selected.");
        }

        var preview = items.Select(i => $"{i.Path} ({ByteFormatter.Format(i.SizeBytes)})").ToList();
        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Delete large files",
                $"Delete {items.Count} user files totaling {ByteFormatter.Format(items.Sum(i => i.SizeBytes))}? This cannot be undone.",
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
        foreach (var item in items)
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                if (File.Exists(item.Path))
                {
                    File.Delete(item.Path);
                    deleted++;
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                errors.Add($"{item.Path}: {ex.Message}");
            }
        }

        var message = $"Deleted {deleted} of {items.Count} files.";
        return errors.Count == 0 ? OperationResult.Ok(message) : OperationResult.Fail(message, errors);
    }

    private static IReadOnlyList<LargeFileItem> Find(
        string folder,
        long minimumBytes,
        int maxResults,
        IProgress<string>? progress,
        CancellationToken cancellationToken)
    {
        if (!Directory.Exists(folder))
        {
            throw new DirectoryNotFoundException(folder);
        }

        var matches = new List<LargeFileItem>();
        var pending = new Stack<string>();
        pending.Push(folder);

        while (pending.Count > 0)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var current = pending.Pop();
            progress?.Report($"Scanning {current}");

            try
            {
                foreach (var file in Directory.EnumerateFiles(current))
                {
                    cancellationToken.ThrowIfCancellationRequested();
                    try
                    {
                        var info = new FileInfo(file);
                        if (info.Exists && info.Length >= minimumBytes)
                        {
                            matches.Add(new LargeFileItem(info.FullName, info.Length, info.LastWriteTimeUtc));
                        }
                    }
                    catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                    {
                        progress?.Report($"Skipped {file}: {ex.Message}");
                    }
                }

                foreach (var dir in Directory.EnumerateDirectories(current))
                {
                    try
                    {
                        if (!File.GetAttributes(dir).HasFlag(FileAttributes.ReparsePoint))
                        {
                            pending.Push(dir);
                        }
                    }
                    catch
                    {
                        // Skip unreadable directories.
                    }
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                progress?.Report($"Skipped {current}: {ex.Message}");
            }
        }

        return matches
            .OrderByDescending(m => m.SizeBytes)
            .Take(maxResults)
            .ToList();
    }
}
