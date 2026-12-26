using System.Windows;
using System.Windows.Controls;
using WinTool.Core.Network;

namespace WinTool.App.Views;

public partial class NetworkView : UserControl
{
    private readonly LocalNetworkScanner _scanner = new();

    public NetworkView()
    {
        InitializeComponent();
        RefreshSubnets();
    }

    private void RefreshSubnets_Click(object sender, RoutedEventArgs e) => RefreshSubnets();

    private void RefreshSubnets()
    {
        try
        {
            var subnets = SubnetCalculator.GetLocalIpv4Subnets();
            SubnetText.Text = subnets.Count == 0
                ? "No active IPv4 subnets were found."
                : "Local subnets: " + string.Join(", ", subnets.Select(s => $"{s.InterfaceName} {s.Address} on {s.Cidr}"));
            StatusText.Text = "Ready.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private async void Scan_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            StatusText.Text = "Scanning local subnets...";
            var profile = ProfileBox.SelectedIndex == 1 ? PortScanProfile.WellKnown : PortScanProfile.Common;
            var hosts = await _scanner.ScanLocalSubnetsAsync(profile, new Progress<string>(s => StatusText.Text = s));
            HostGrid.ItemsSource = hosts.Select(h => new HostRow(h)).ToList();
            StatusText.Text = $"Found {hosts.Count} hosts on the local network.";
        }
        catch (Exception ex)
        {
            StatusText.Text = ex.Message;
        }
    }

    private sealed class HostRow
    {
        public HostRow(DiscoveredHost host)
        {
            Address = host.Address.ToString();
            HostName = host.HostName ?? "";
            Mac = host.MacAddress ?? "";
            Vendor = host.Vendor ?? "";
            Latency = host.LatencyMs is null ? "" : $"{host.LatencyMs:0.0} ms";
            Ping = host.PingReplied ? "Yes" : "No";
            Ports = host.OpenPorts.Count == 0
                ? "(none found)"
                : string.Join(", ", host.OpenPorts.Select(p =>
                    string.IsNullOrWhiteSpace(p.Banner)
                        ? $"{p.Port}/{p.Service}"
                        : $"{p.Port}/{p.Service} ({TrimBanner(p.Banner)})"));
        }

        public string Address { get; }
        public string HostName { get; }
        public string Mac { get; }
        public string Vendor { get; }
        public string Latency { get; }
        public string Ping { get; }
        public string Ports { get; }

        private static string TrimBanner(string banner) =>
            banner.Length <= 60 ? banner : banner[..57] + "...";
    }
}
