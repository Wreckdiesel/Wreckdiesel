using System.Windows;
using WinTool.App.Dialogs;
using WinTool.Core.Safety;

namespace WinTool.App.Services;

public sealed class WpfConfirmationService : IConfirmationService
{
    public Task<bool> ConfirmAsync(ConfirmationRequest request, CancellationToken cancellationToken = default)
    {
        var dispatcher = Application.Current?.Dispatcher
            ?? throw new InvalidOperationException("The WPF dispatcher is not available.");

        if (dispatcher.CheckAccess())
        {
            return Task.FromResult(ShowDialog(request));
        }

        return dispatcher.InvokeAsync(() => ShowDialog(request)).Task;
    }

    private static bool ShowDialog(ConfirmationRequest request)
    {
        var dialog = new ConfirmDialog(request)
        {
            Owner = Application.Current?.MainWindow
        };
        return dialog.ShowDialog() == true;
    }
}
