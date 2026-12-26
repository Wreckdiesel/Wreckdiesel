using System.Security.Cryptography;

namespace WinTool.Core.Disk;

public sealed class DuplicateFinder
{
    public Task<IReadOnlyList<DuplicateGroup>> FindAsync(
        string folder,
        IProgress<string>? progress = null,
        CancellationToken cancellationToken = default)
    {
        return Task.Run(() => Find(folder, progress, cancellationToken), cancellationToken);
    }

    private static IReadOnlyList<DuplicateGroup> Find(
        string folder,
        IProgress<string>? progress,
        CancellationToken cancellationToken)
    {
        if (!Directory.Exists(folder))
        {
            throw new DirectoryNotFoundException(folder);
        }

        var bySize = new Dictionary<long, List<string>>();
        foreach (var file in EnumerateFilesSafe(folder))
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                var info = new FileInfo(file);
                if (!info.Exists || info.Length == 0)
                {
                    continue;
                }

                if (!bySize.TryGetValue(info.Length, out var list))
                {
                    list = [];
                    bySize[info.Length] = list;
                }

                list.Add(info.FullName);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                progress?.Report($"Skipped {file}: {ex.Message}");
            }
        }

        var groups = new List<DuplicateGroup>();
        foreach (var pair in bySize.Where(p => p.Value.Count > 1))
        {
            cancellationToken.ThrowIfCancellationRequested();
            progress?.Report($"Hashing {pair.Value.Count} files of {pair.Key} bytes...");

            var byHash = new Dictionary<string, List<string>>(StringComparer.OrdinalIgnoreCase);
            foreach (var path in pair.Value)
            {
                cancellationToken.ThrowIfCancellationRequested();
                try
                {
                    var hash = HashFile(path);
                    if (!byHash.TryGetValue(hash, out var list))
                    {
                        list = [];
                        byHash[hash] = list;
                    }

                    list.Add(path);
                }
                catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                {
                    progress?.Report($"Skipped {path}: {ex.Message}");
                }
            }

            foreach (var hashGroup in byHash.Where(g => g.Value.Count > 1))
            {
                groups.Add(new DuplicateGroup(hashGroup.Key, pair.Key, hashGroup.Value.OrderBy(p => p, StringComparer.OrdinalIgnoreCase).ToList()));
            }
        }

        return groups.OrderByDescending(g => g.WastedBytes).ToList();
    }

    internal static string HashFile(string path)
    {
        using var stream = File.OpenRead(path);
        var hash = SHA256.HashData(stream);
        return Convert.ToHexString(hash);
    }

    private static IEnumerable<string> EnumerateFilesSafe(string folder)
    {
        var pending = new Stack<string>();
        pending.Push(folder);

        while (pending.Count > 0)
        {
            var current = pending.Pop();
            IEnumerable<string> files;
            IEnumerable<string> dirs;
            try
            {
                files = Directory.EnumerateFiles(current);
                dirs = Directory.EnumerateDirectories(current);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                continue;
            }

            foreach (var file in files)
            {
                yield return file;
            }

            foreach (var dir in dirs)
            {
                try
                {
                    var attributes = File.GetAttributes(dir);
                    if (attributes.HasFlag(FileAttributes.ReparsePoint))
                    {
                        continue;
                    }
                }
                catch
                {
                    continue;
                }

                pending.Push(dir);
            }
        }
    }
}
