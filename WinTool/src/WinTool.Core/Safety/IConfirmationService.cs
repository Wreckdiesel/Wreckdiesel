namespace WinTool.Core.Safety;

public interface IConfirmationService
{
    Task<bool> ConfirmAsync(ConfirmationRequest request, CancellationToken cancellationToken = default);
}
