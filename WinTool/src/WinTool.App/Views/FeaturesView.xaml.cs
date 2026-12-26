using System.Windows;
using System.Windows.Controls;
using WinTool.Core.Features;
using WinTool.Core.Platform;
using WinTool.Core.Safety;

namespace WinTool.App.Views;

public partial class FeaturesView : UserControl
{
    private readonly WindowsFeatureService _features;

    public FeaturesView(IConfirmationService confirmation)
    {
        InitializeComponent();
        _features = new WindowsFeatureService(confirmation);
        StatusText.Text = RuntimePlatform.IsWindows
            ? "Refresh to load optional features."
            : "Windows feature management requires Windows and DISM.";
    }

    private async void Refresh_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            StatusText.Text = "Loading Windows features...";
            var features = await _features.ListAsync();
            FeatureGrid.ItemsSource = features;
            StatusText.Text = features.Count == 0
                ? "No features were returned. DISM needs Windows and administrator rights."
                : $"Loaded {features.Count} features.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void Enable_Click(object sender, RoutedEventArgs e) => await SetSelectedAsync(enable: true);
    private async void Disable_Click(object sender, RoutedEventArgs e) => await SetSelectedAsync(enable: false);

    private async Task SetSelectedAsync(bool enable)
    {
        if (FeatureGrid.SelectedItem is not WindowsFeature feature)
        {
            StatusText.Text = "Select a feature first.";
            return;
        }

        var result = await _features.SetEnabledAsync(feature, enable);
        StatusText.Text = result.Message;
    }
}
