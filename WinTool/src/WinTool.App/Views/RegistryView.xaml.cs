using System.Windows;
using System.Windows.Controls;
using WinTool.Core.Platform;
using WinTool.Core.Registry;
using WinTool.Core.Safety;

namespace WinTool.App.Views;

public partial class RegistryView : UserControl
{
    private readonly RegistryScanner _scanner;
    private readonly RegistryCleaner _cleaner;
    private readonly RegistryCompactor _compactor;
    private readonly RegistryBackup _backup = new();

    public RegistryView(IConfirmationService confirmation)
    {
        InitializeComponent();
        _scanner = new RegistryScanner(new WindowsRegistryInventory(), new FileSystemPathProbe());
        _cleaner = new RegistryCleaner(confirmation, _backup);
        _compactor = new RegistryCompactor(confirmation, _backup);
        StatusText.Text = RuntimePlatform.IsWindows
            ? "Ready. Clean and compact write backups under LocalAppData\\WinTool\\Backups."
            : "Registry scan, clean, and compact require Windows.";
        RefreshHives();
    }

    private void Scan_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            if (!RuntimePlatform.IsWindows)
            {
                StatusText.Text = "Registry scan requires Windows.";
                return;
            }

            var issues = _scanner.Scan();
            IssueGrid.ItemsSource = issues.Select(i => new IssueRow(i)).ToList();
            RefreshHives();
            StatusText.Text = $"Found {issues.Count} leftover registry entries.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void Clean_Click(object sender, RoutedEventArgs e)
    {
        var selected = IssueGrid.SelectedItems.OfType<IssueRow>().Select(r => r.Issue).ToList();
        if (selected.Count == 0)
        {
            StatusText.Text = "Select registry leftovers to clean.";
            return;
        }

        var result = await _cleaner.CleanAsync(selected);
        StatusText.Text = result.Message;
        if (result.Succeeded)
        {
            Scan_Click(sender, e);
        }
    }

    private async void Compact_Click(object sender, RoutedEventArgs e)
    {
        var result = await _compactor.CompactAsync();
        StatusText.Text = result.Details.Count == 0
            ? result.Message
            : result.Message + " " + string.Join(" ", result.Details.Take(3));
        RefreshHives();
    }

    private void RefreshHives()
    {
        HiveList.ItemsSource = _backup.MeasureLiveHives()
            .Select(h => $"{h.Name}: {ByteFormatter.Format(h.SizeBytes)}")
            .DefaultIfEmpty(RuntimePlatform.IsWindows ? "Hive files could not be read." : "Hive sizes are available on Windows.")
            .ToList();
    }

    private sealed class IssueRow
    {
        public IssueRow(RegistryIssue issue)
        {
            Issue = issue;
            Source = issue.Record.Source;
            Key = $"{issue.Record.Hive}\\{issue.Record.KeyPath} [{issue.Record.ValueName}]";
            Reason = issue.Reason;
            MissingPath = issue.MissingPath;
        }

        public RegistryIssue Issue { get; }
        public string Source { get; }
        public string Key { get; }
        public string Reason { get; }
        public string MissingPath { get; }
    }
}
