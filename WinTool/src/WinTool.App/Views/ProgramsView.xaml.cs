using System.Windows;
using System.Windows.Controls;
using WinTool.Core.Platform;
using WinTool.Core.Programs;
using WinTool.Core.Safety;

namespace WinTool.App.Views;

public partial class ProgramsView : UserControl
{
    private readonly ProgramInventory _inventory = new();
    private readonly ProgramUninstaller _uninstaller;
    private IReadOnlyList<InstalledProgram> _programs = Array.Empty<InstalledProgram>();

    public ProgramsView(IConfirmationService confirmation)
    {
        InitializeComponent();
        _uninstaller = new ProgramUninstaller(confirmation);
        Refresh();
    }

    private void Refresh_Click(object sender, RoutedEventArgs e) => Refresh();
    private void Filter_Click(object sender, RoutedEventArgs e) => Bind();

    private void Refresh()
    {
        _programs = _inventory.ListInstalled();
        Bind();
        StatusText.Text = RuntimePlatform.IsWindows
            ? $"Found {_programs.Count} installed programs."
            : "Installed program inventory requires Windows.";
    }

    private void Bind()
    {
        var filter = FilterBox.Text?.Trim() ?? string.Empty;
        var rows = _programs
            .Where(p => filter.Length == 0 || p.DisplayName.Contains(filter, StringComparison.OrdinalIgnoreCase))
            .Select(p => new ProgramRow(p))
            .ToList();
        ProgramGrid.ItemsSource = rows;
    }

    private async void Uninstall_Click(object sender, RoutedEventArgs e)
    {
        if (ProgramGrid.SelectedItem is not ProgramRow row)
        {
            StatusText.Text = "Select a program to uninstall.";
            return;
        }

        var result = await _uninstaller.UninstallAsync(row.Program);
        StatusText.Text = result.Message;
    }

    private sealed class ProgramRow
    {
        public ProgramRow(InstalledProgram program)
        {
            Program = program;
            DisplayName = program.DisplayName;
            Publisher = program.Publisher ?? "";
            Version = program.Version ?? "";
            SizeText = program.EstimatedSizeKb is long kb ? ByteFormatter.Format(kb * 1024) : "";
        }

        public InstalledProgram Program { get; }
        public string DisplayName { get; }
        public string Publisher { get; }
        public string Version { get; }
        public string SizeText { get; }
    }
}
