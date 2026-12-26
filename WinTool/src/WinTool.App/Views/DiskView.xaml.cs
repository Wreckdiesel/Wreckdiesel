using System.Collections.ObjectModel;
using System.Windows;
using System.Windows.Controls;
using Microsoft.Win32;
using WinTool.Core.Disk;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.App.Views;

public partial class DiskView : UserControl
{
    private readonly JunkScanner _junkScanner = new();
    private readonly JunkCleaner _junkCleaner;
    private readonly DuplicateFinder _duplicateFinder = new();
    private readonly DuplicateCleaner _duplicateCleaner;
    private readonly FileOrganizer _organizer;
    private readonly LargeFileFinder _largeFiles;
    private readonly SsdTrimService _trim;
    private IReadOnlyList<JunkRoot> _junkRoots = Array.Empty<JunkRoot>();
    private IReadOnlyList<DuplicateGroup> _duplicateGroups = Array.Empty<DuplicateGroup>();

    public DiskView(IConfirmationService confirmation)
    {
        InitializeComponent();
        _junkCleaner = new JunkCleaner(confirmation);
        _duplicateCleaner = new DuplicateCleaner(confirmation);
        _organizer = new FileOrganizer(confirmation);
        _largeFiles = new LargeFileFinder(confirmation);
        _trim = new SsdTrimService(confirmation);
        StatusText.Text = RuntimePlatform.IsWindows
            ? "Ready."
            : "Junk roots, TRIM, and live Windows folders need Windows. You can still point duplicate, organize, and large-file scans at a local folder.";
    }

    private async void ScanJunk_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            _junkRoots = _junkScanner.GetDefaultRoots();
            if (_junkRoots.Count == 0)
            {
                StatusText.Text = "No Windows junk folders are available on this system.";
                JunkGrid.ItemsSource = null;
                return;
            }

            StatusText.Text = "Scanning junk folders...";
            var result = await _junkScanner.ScanAsync(_junkRoots, new Progress<string>(s => StatusText.Text = s));
            JunkGrid.ItemsSource = result.Items.Select(i => new JunkRow(i)).ToList();
            StatusText.Text = $"Found {result.Items.Count} junk files totaling {ByteFormatter.Format(result.TotalBytes)}.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void CleanJunk_Click(object sender, RoutedEventArgs e)
    {
        var selected = JunkGrid.SelectedItems.OfType<JunkRow>().Select(r => r.Item).ToList();
        if (selected.Count == 0)
        {
            StatusText.Text = "Select junk files to clean.";
            return;
        }

        var result = await _junkCleaner.CleanAsync(selected, _junkRoots);
        StatusText.Text = result.Message;
        if (result.Succeeded)
        {
            ScanJunk_Click(sender, e);
        }
    }

    private void ChooseDuplicateFolder_Click(object sender, RoutedEventArgs e) => DuplicateFolderBox.Text = PickFolder() ?? DuplicateFolderBox.Text;
    private void ChooseOrganizeFolder_Click(object sender, RoutedEventArgs e) => OrganizeFolderBox.Text = PickFolder() ?? OrganizeFolderBox.Text;
    private void ChooseLargeFolder_Click(object sender, RoutedEventArgs e) => LargeFolderBox.Text = PickFolder() ?? LargeFolderBox.Text;

    private async void FindDuplicates_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            StatusText.Text = "Looking for duplicates...";
            _duplicateGroups = await _duplicateFinder.FindAsync(DuplicateFolderBox.Text, new Progress<string>(s => StatusText.Text = s));
            var rows = new ObservableCollection<DuplicateRow>();
            foreach (var group in _duplicateGroups)
            {
                for (var i = 0; i < group.Paths.Count; i++)
                {
                    rows.Add(new DuplicateRow(group, group.Paths[i], keep: i == 0));
                }
            }

            DuplicateGrid.ItemsSource = rows;
            StatusText.Text = $"Found {_duplicateGroups.Count} duplicate groups.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void DeleteDuplicates_Click(object sender, RoutedEventArgs e)
    {
        var rows = DuplicateGrid.Items.OfType<DuplicateRow>().Where(r => r.MarkedForDelete).ToList();
        var result = await _duplicateCleaner.DeleteCopiesAsync(_duplicateGroups, rows.Select(r => r.Path).ToList());
        StatusText.Text = result.Message;
        if (result.Succeeded)
        {
            FindDuplicates_Click(sender, e);
        }
    }

    private void PreviewOrganize_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            OrganizeGrid.ItemsSource = _organizer.Preview(OrganizeFolderBox.Text);
            StatusText.Text = "Review the planned moves, then choose Organize.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void Organize_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            OrganizeGrid.ItemsSource = _organizer.Preview(OrganizeFolderBox.Text);
            var result = await _organizer.OrganizeAsync(OrganizeFolderBox.Text);
            StatusText.Text = result.Message;
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void FindLarge_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            if (!int.TryParse(LargeMinMbBox.Text, out var mb) || mb < 1)
            {
                StatusText.Text = "Enter a minimum size in MB.";
                return;
            }

            StatusText.Text = "Searching for large files...";
            var items = await _largeFiles.FindAsync(LargeFolderBox.Text, mb * 1024L * 1024L, progress: new Progress<string>(s => StatusText.Text = s));
            LargeGrid.ItemsSource = items.Select(i => new LargeRow(i)).ToList();
            StatusText.Text = $"Found {items.Count} files at least {mb} MB.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void DeleteLarge_Click(object sender, RoutedEventArgs e)
    {
        var selected = LargeGrid.SelectedItems.OfType<LargeRow>().Select(r => r.Item).ToList();
        var result = await _largeFiles.DeleteAsync(selected);
        StatusText.Text = result.Message;
        if (result.Succeeded)
        {
            FindLarge_Click(sender, e);
        }
    }

    private void RefreshVolumes_Click(object sender, RoutedEventArgs e)
    {
        var volumes = _trim.ListVolumes();
        VolumeGrid.ItemsSource = volumes.Select(v => new VolumeRow(v)).ToList();
        StatusText.Text = volumes.Count == 0
            ? "Volume information is available on Windows."
            : $"Found {volumes.Count} fixed volumes.";
    }

    private async void Trim_Click(object sender, RoutedEventArgs e)
    {
        if (VolumeGrid.SelectedItem is not VolumeRow row)
        {
            StatusText.Text = "Select a volume to TRIM.";
            return;
        }

        var result = await _trim.TrimAsync(row.DriveLetter);
        StatusText.Text = result.Message;
    }

    private static string? PickFolder()
    {
        var dialog = new OpenFolderDialog { Title = "Choose a folder" };
        return dialog.ShowDialog() == true ? dialog.FolderName : null;
    }

    private sealed class JunkRow
    {
        public JunkRow(JunkItem item)
        {
            Item = item;
            RootName = item.RootName;
            Path = item.Path;
            SizeText = ByteFormatter.Format(item.SizeBytes);
        }

        public JunkItem Item { get; }
        public string RootName { get; }
        public string Path { get; }
        public string SizeText { get; }
    }

    private sealed class DuplicateRow
    {
        public DuplicateRow(DuplicateGroup group, string path, bool keep)
        {
            Path = path;
            SizeText = ByteFormatter.Format(group.SizeBytes);
            GroupLabel = keep ? "Keep" : "Extra copy";
            MarkedForDelete = !keep;
        }

        public string GroupLabel { get; }
        public string Path { get; }
        public string SizeText { get; }
        public bool MarkedForDelete { get; set; }
    }

    private sealed class LargeRow
    {
        public LargeRow(LargeFileItem item)
        {
            Item = item;
            Path = item.Path;
            SizeText = ByteFormatter.Format(item.SizeBytes);
            LastWriteUtc = item.LastWriteUtc;
        }

        public LargeFileItem Item { get; }
        public string Path { get; }
        public string SizeText { get; }
        public DateTime LastWriteUtc { get; }
    }

    private sealed class VolumeRow
    {
        public VolumeRow(VolumeTrimInfo info)
        {
            DriveLetter = info.DriveLetter;
            Label = info.Label;
            FileSystem = info.FileSystem;
            SizeText = ByteFormatter.Format(info.TotalBytes);
            FreeText = ByteFormatter.Format(info.FreeBytes);
            SsdText = info.IsSolidState is null ? "Unknown" : info.IsSolidState.Value ? "Yes" : "No";
        }

        public string DriveLetter { get; }
        public string Label { get; }
        public string FileSystem { get; }
        public string SizeText { get; }
        public string FreeText { get; }
        public string SsdText { get; }
    }
}
