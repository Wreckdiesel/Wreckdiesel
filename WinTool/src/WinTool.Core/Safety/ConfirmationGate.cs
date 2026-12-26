namespace WinTool.Core.Safety;

/// <summary>
/// Every destructive operation must pass through this gate: build a preview, then
/// require an explicit yes. A missing or negative confirmation never proceeds.
/// </summary>
public sealed class ConfirmationGate
{
    private readonly IConfirmationService _confirmation;

    public ConfirmationGate(IConfirmationService confirmation)
    {
        _confirmation = confirmation ?? throw new ArgumentNullException(nameof(confirmation));
    }

    public async Task<bool> ApproveAsync(ConfirmationRequest request, CancellationToken cancellationToken = default)
    {
        ArgumentNullException.ThrowIfNull(request);

        if (request.PreviewItems.Count == 0)
        {
            return false;
        }

        return await _confirmation.ConfirmAsync(request, cancellationToken).ConfigureAwait(false);
    }
}
