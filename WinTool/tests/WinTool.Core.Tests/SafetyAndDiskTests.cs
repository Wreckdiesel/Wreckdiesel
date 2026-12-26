using WinTool.Core.Disk;
using WinTool.Core.Safety;

namespace WinTool.Core.Tests;

public class SafetyAndDiskTests
{
    [Fact]
    public async Task ConfirmationGate_RejectsEmptyPreview()
    {
        var confirm = new ScriptedConfirmation(true);
        var gate = new ConfirmationGate(confirm);
        var approved = await gate.ApproveAsync(new ConfirmationRequest("t", "s", [], DestructiveAction.DeleteFiles));
        Assert.False(approved);
        Assert.Empty(confirm.Requests);
    }

    [Fact]
    public async Task JunkCleaner_DoesNotDeleteWithoutConfirmation()
    {
        using var folder = new TempFolder();
        var file = folder.Write("junk.tmp", "leftover");
        var confirm = new ScriptedConfirmation(false);
        var cleaner = new JunkCleaner(confirm);
        var item = new JunkItem("User temp", file, new FileInfo(file).Length, false);
        var root = new JunkRoot("User temp", folder.Path, "test");

        var result = await cleaner.CleanAsync([item], [root]);

        Assert.True(result.Cancelled);
        Assert.True(File.Exists(file));
        Assert.Single(confirm.Requests);
        Assert.Contains(file, confirm.Requests[0].PreviewItems[0]);
    }

    [Fact]
    public async Task JunkCleaner_DeletesAfterConfirmation()
    {
        using var folder = new TempFolder();
        var file = folder.Write("junk.tmp", "leftover");
        var cleaner = new JunkCleaner(new ScriptedConfirmation(true));
        var item = new JunkItem("User temp", file, new FileInfo(file).Length, false);
        var root = new JunkRoot("User temp", folder.Path, "test");

        var result = await cleaner.CleanAsync([item], [root]);

        Assert.True(result.Succeeded);
        Assert.False(File.Exists(file));
    }

    [Fact]
    public async Task JunkCleaner_RefusesPathsOutsideScannedRoots()
    {
        using var allowed = new TempFolder();
        using var other = new TempFolder();
        var file = other.Write("secret.txt", "user file");
        var cleaner = new JunkCleaner(new ScriptedConfirmation(true));
        var item = new JunkItem("User temp", file, 4, false);
        var root = new JunkRoot("User temp", allowed.Path, "test");

        var result = await cleaner.CleanAsync([item], [root]);

        Assert.False(result.Succeeded);
        Assert.True(File.Exists(file));
    }

    [Fact]
    public async Task DuplicateFinder_GroupsIdenticalFiles()
    {
        using var folder = new TempFolder();
        folder.Write("a.txt", "same-bytes");
        folder.Write("nested/b.txt", "same-bytes");
        folder.Write("c.txt", "different");

        var groups = await new DuplicateFinder().FindAsync(folder.Path);

        Assert.Single(groups);
        Assert.Equal(2, groups[0].Paths.Count);
    }

    [Fact]
    public async Task DuplicateCleaner_KeepsOneCopyAndRequiresConfirmation()
    {
        using var folder = new TempFolder();
        var first = folder.Write("keep.txt", "dup");
        var second = folder.Write("copy.txt", "dup");
        var groups = await new DuplicateFinder().FindAsync(folder.Path);

        var denied = new DuplicateCleaner(new ScriptedConfirmation(false));
        var cancelled = await denied.DeleteCopiesAsync(groups, [second]);
        Assert.True(cancelled.Cancelled);
        Assert.True(File.Exists(second));

        var all = new DuplicateCleaner(new ScriptedConfirmation(true));
        var refused = await all.DeleteCopiesAsync(groups, [first, second]);
        Assert.False(refused.Succeeded);
        Assert.True(File.Exists(first));
        Assert.True(File.Exists(second));

        var allowed = new DuplicateCleaner(new ScriptedConfirmation(true));
        var deleted = await allowed.DeleteCopiesAsync(groups, [second]);
        Assert.True(deleted.Succeeded);
        Assert.True(File.Exists(first));
        Assert.False(File.Exists(second));
    }

    [Fact]
    public async Task FileOrganizer_PreviewsThenMovesAfterConfirmation()
    {
        using var folder = new TempFolder();
        var photo = folder.Write("photo.jpg", "img");
        var organizer = new FileOrganizer(new ScriptedConfirmation(true));

        var preview = organizer.Preview(folder.Path);
        Assert.Single(preview);
        Assert.Equal("Images", preview[0].Category);

        var result = await organizer.OrganizeAsync(folder.Path);
        Assert.True(result.Succeeded);
        Assert.False(File.Exists(photo));
        Assert.True(File.Exists(Path.Combine(folder.Path, "Images", "photo.jpg")));
    }

    [Fact]
    public async Task FileOrganizer_DoesNotMoveWhenCancelled()
    {
        using var folder = new TempFolder();
        var photo = folder.Write("photo.jpg", "img");
        var organizer = new FileOrganizer(new ScriptedConfirmation(false));

        var result = await organizer.OrganizeAsync(folder.Path);

        Assert.True(result.Cancelled);
        Assert.True(File.Exists(photo));
    }

    [Fact]
    public async Task LargeFileFinder_ListsAndRequiresConfirmationToDelete()
    {
        using var folder = new TempFolder();
        var big = folder.Write("big.bin", new string('x', 2048));
        folder.Write("small.bin", "x");
        var finder = new LargeFileFinder(new ScriptedConfirmation(false));

        var found = await finder.FindAsync(folder.Path, 1024);
        Assert.Single(found);
        Assert.Equal(big, found[0].Path);

        var result = await finder.DeleteAsync(found);
        Assert.True(result.Cancelled);
        Assert.True(File.Exists(big));
    }

    [Fact]
    public async Task JunkScanner_FindsFilesInProvidedRoots()
    {
        using var folder = new TempFolder();
        folder.Write("one.tmp", "12345");
        var result = await new JunkScanner().ScanAsync([new JunkRoot("Test", folder.Path, "test")]);
        Assert.Single(result.Items);
        Assert.Equal(5, result.TotalBytes);
    }
}
