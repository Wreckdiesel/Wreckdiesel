using System.Windows;
using WinTool.Core.Safety;

namespace WinTool.App.Dialogs;

public partial class ConfirmDialog : Window
{
    public ConfirmDialog(ConfirmationRequest request)
    {
        InitializeComponent();
        Title = request.Title;
        TitleText.Text = request.Title;
        SummaryText.Text = request.Summary;
        PreviewList.ItemsSource = request.PreviewItems;
        UserFileWarning.Visibility = request.IsUserFileDeletion ? Visibility.Visible : Visibility.Collapsed;
        ConfirmButton.Content = "Confirm";
    }

    private void Confirm_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = true;
        Close();
    }

    private void Cancel_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = false;
        Close();
    }
}
