using System.Windows;
using WinTool.App.Services;
using WinTool.App.Views;
using WinTool.Core.Platform;

namespace WinTool.App;

public partial class MainWindow : Window
{
    private readonly WpfConfirmationService _confirmation = new();

    public MainWindow()
    {
        InitializeComponent();
        AdminStatus.Text = RuntimePlatform.IsWindows
            ? (RuntimePlatform.IsAdministrator ? "Running as administrator." : "Not elevated. Some actions will fail.")
            : "This UI is built for Windows. Core scans can be tested here; live maintenance needs Windows.";
        PageHost.Content = new DiskView(_confirmation);
    }

    private void ShowDisk_Click(object sender, RoutedEventArgs e) => PageHost.Content = new DiskView(_confirmation);
    private void ShowRegistry_Click(object sender, RoutedEventArgs e) => PageHost.Content = new RegistryView(_confirmation);
    private void ShowNetwork_Click(object sender, RoutedEventArgs e) => PageHost.Content = new NetworkView();
    private void ShowPrograms_Click(object sender, RoutedEventArgs e) => PageHost.Content = new ProgramsView(_confirmation);
    private void ShowFeatures_Click(object sender, RoutedEventArgs e) => PageHost.Content = new FeaturesView(_confirmation);
}
