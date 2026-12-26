using WinTool.Core.Safety;

namespace WinTool.Core.Disk;

public sealed class FileOrganizer
{
    private static readonly Dictionary<string, string> Categories = new(StringComparer.OrdinalIgnoreCase)
    {
        [".jpg"] = "Images", [".jpeg"] = "Images", [".png"] = "Images", [".gif"] = "Images",
        [".bmp"] = "Images", [".webp"] = "Images", [".svg"] = "Images", [".heic"] = "Images",
        [".mp4"] = "Videos", [".mkv"] = "Videos", [".avi"] = "Videos", [".mov"] = "Videos", [".wmv"] = "Videos",
        [".mp3"] = "Audio", [".wav"] = "Audio", [".flac"] = "Audio", [".aac"] = "Audio", [".ogg"] = "Audio",
        [".pdf"] = "Documents", [".doc"] = "Documents", [".docx"] = "Documents", [".xls"] = "Documents",
        [".xlsx"] = "Documents", [".ppt"] = "Documents", [".pptx"] = "Documents", [".txt"] = "Documents",
        [".rtf"] = "Documents", [".odt"] = "Documents", [".csv"] = "Documents",
        [".zip"] = "Archives", [".rar"] = "Archives", [".7z"] = "Archives", [".tar"] = "Archives", [".gz"] = "Archives",
        [".exe"] = "Installers", [".msi"] = "Installers",
        [".cs"] = "Code", [".js"] = "Code", [".ts"] = "Code", [".py"] = "Code", [".json"] = "Code", [".xml"] = "Code"
    };

    private readonly ConfirmationGate _gate;

    public FileOrganizer(IConfirmationService confirmation)
    {
        _gate = new ConfirmationGate(confirmation);
    }

    public IReadOnlyList<OrganizeMove> Preview(string folder)
    {
        if (!Directory.Exists(folder))
        {
            throw new DirectoryNotFoundException(folder);
        }

        var moves = new List<OrganizeMove>();
        foreach (var file in Directory.EnumerateFiles(folder))
        {
            var name = Path.GetFileName(file);
            var category = CategoryFor(name);
            var destinationDir = Path.Combine(folder, category);
            var destination = UniqueDestination(destinationDir, name);
            moves.Add(new OrganizeMove(file, destination, category));
        }

        return moves;
    }

    public async Task<OperationResult> OrganizeAsync(string folder, CancellationToken cancellationToken = default)
    {
        var moves = Preview(folder);
        if (moves.Count == 0)
        {
            return OperationResult.Fail("No files in the selected folder need organizing.");
        }

        var preview = moves.Select(m => $"{m.SourcePath} -> {m.DestinationPath}").ToList();
        var approved = await _gate.ApproveAsync(
            new ConfirmationRequest(
                "Organize files",
                $"Move {moves.Count} files in {folder} into type folders? Files stay on this computer.",
                preview,
                DestructiveAction.MoveFiles,
                isUserFileDeletion: false),
            cancellationToken).ConfigureAwait(false);

        if (!approved)
        {
            return OperationResult.CreateCancelled();
        }

        var moved = 0;
        var errors = new List<string>();
        foreach (var move in moves)
        {
            cancellationToken.ThrowIfCancellationRequested();
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(move.DestinationPath)!);
                File.Move(move.SourcePath, move.DestinationPath);
                moved++;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                errors.Add($"{move.SourcePath}: {ex.Message}");
            }
        }

        var message = $"Moved {moved} of {moves.Count} files.";
        return errors.Count == 0 ? OperationResult.Ok(message) : OperationResult.Fail(message, errors);
    }

    internal static string CategoryFor(string fileName)
    {
        var ext = Path.GetExtension(fileName);
        return Categories.TryGetValue(ext, out var category) ? category : "Other";
    }

    private static string UniqueDestination(string directory, string fileName)
    {
        var destination = Path.Combine(directory, fileName);
        if (!File.Exists(destination))
        {
            return destination;
        }

        var stem = Path.GetFileNameWithoutExtension(fileName);
        var ext = Path.GetExtension(fileName);
        for (var i = 1; i < 10_000; i++)
        {
            var candidate = Path.Combine(directory, $"{stem} ({i}){ext}");
            if (!File.Exists(candidate))
            {
                return candidate;
            }
        }

        return Path.Combine(directory, $"{stem} ({Guid.NewGuid():N}){ext}");
    }
}
