using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;

namespace WinTool.Core.Network;

/// <summary>
/// Local administrator inventory: discover hosts on this machine's IPv4 subnets
/// and list open TCP ports plus service names. Uses ordinary TCP connect and
/// optional banner reads. It does not authenticate, exploit, or hide the scan.
/// </summary>
public sealed class LocalNetworkScanner
{
    private static readonly int[] DiscoveryPorts = [445, 135, 22, 80, 443];

    public async Task<IReadOnlyList<DiscoveredHost>> ScanLocalSubnetsAsync(
        PortScanProfile profile,
        IProgress<string>? progress = null,
        CancellationToken cancellationToken = default)
    {
        var subnets = SubnetCalculator.GetLocalIpv4Subnets();
        if (subnets.Count == 0)
        {
            return Array.Empty<DiscoveredHost>();
        }

        var hosts = new List<DiscoveredHost>();
        foreach (var subnet in subnets)
        {
            cancellationToken.ThrowIfCancellationRequested();
            progress?.Report($"Scanning {subnet.InterfaceName} {subnet.Cidr}...");
            var found = await ScanSubnetAsync(subnet, profile, progress, cancellationToken).ConfigureAwait(false);
            hosts.AddRange(found);
        }

        return hosts
            .GroupBy(h => h.Address.ToString())
            .Select(g => g.First())
            .OrderBy(h => SubnetCalculator.ToUInt(h.Address))
            .ToList();
    }

    public async Task<IReadOnlyList<DiscoveredHost>> ScanSubnetAsync(
        LocalSubnet subnet,
        PortScanProfile profile,
        IProgress<string>? progress = null,
        CancellationToken cancellationToken = default)
    {
        var local = SubnetCalculator.GetLocalIpv4Subnets();
        if (!local.Any(s => s.Cidr == subnet.Cidr && s.Address.Equals(subnet.Address)))
        {
            // Allow a subnet object built from a current local interface even if the list was rebuilt.
            if (!local.Any(s => SubnetCalculator.IsOnLocalSubnet(subnet.Address, [s]) && s.Network.Equals(subnet.Network)))
            {
                throw new InvalidOperationException("WinTool only scans subnets attached to this computer.");
            }
        }

        var addresses = SubnetCalculator.EnumerateHosts(subnet);
        var ports = ServiceCatalog.PortsFor(profile);
        var results = new List<DiscoveredHost>();
        using var throttle = new SemaphoreSlim(32);

        var tasks = addresses.Select(async address =>
        {
            await throttle.WaitAsync(cancellationToken).ConfigureAwait(false);
            try
            {
                return await ProbeHostAsync(address, ports, cancellationToken).ConfigureAwait(false);
            }
            finally
            {
                throttle.Release();
            }
        });

        foreach (var host in await Task.WhenAll(tasks).ConfigureAwait(false))
        {
            if (host is not null)
            {
                progress?.Report($"Found {host.Address} ({host.OpenPorts.Count} open ports)");
                results.Add(host);
            }
        }

        return results.OrderBy(h => SubnetCalculator.ToUInt(h.Address)).ToList();
    }

    public async Task<DiscoveredHost?> ProbeHostAsync(
        IPAddress address,
        IReadOnlyList<int> ports,
        CancellationToken cancellationToken = default)
    {
        var local = SubnetCalculator.GetLocalIpv4Subnets();
        if (!SubnetCalculator.IsOnLocalSubnet(address, local) && !IPAddress.IsLoopback(address))
        {
            throw new InvalidOperationException($"{address} is not on a local subnet of this computer.");
        }

        var pingReplied = await PingAsync(address, cancellationToken).ConfigureAwait(false);
        var open = new List<OpenPortInfo>();

        foreach (var port in ports)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var banner = await TryConnectAsync(address, port, cancellationToken).ConfigureAwait(false);
            if (banner.Open)
            {
                open.Add(new OpenPortInfo(port, ServiceCatalog.NameFor(port), banner.Banner));
            }
        }

        if (!pingReplied && open.Count == 0)
        {
            var discovered = false;
            foreach (var port in DiscoveryPorts)
            {
                var probe = await TryConnectAsync(address, port, cancellationToken).ConfigureAwait(false);
                if (probe.Open)
                {
                    discovered = true;
                    if (ports.Contains(port) && open.All(p => p.Port != port))
                    {
                        open.Add(new OpenPortInfo(port, ServiceCatalog.NameFor(port), probe.Banner));
                    }
                }
            }

            if (!discovered)
            {
                return null;
            }
        }

        var hostName = await TryResolveAsync(address, cancellationToken).ConfigureAwait(false);
        return new DiscoveredHost(address, hostName, pingReplied, open);
    }

    private static async Task<bool> PingAsync(IPAddress address, CancellationToken cancellationToken)
    {
        try
        {
            using var ping = new Ping();
            using var registration = cancellationToken.Register(() => ping.SendAsyncCancel());
            var reply = await ping.SendPingAsync(address, 400).ConfigureAwait(false);
            return reply.Status == IPStatus.Success;
        }
        catch
        {
            return false;
        }
    }

    private static async Task<(bool Open, string? Banner)> TryConnectAsync(
        IPAddress address,
        int port,
        CancellationToken cancellationToken)
    {
        try
        {
            using var client = new TcpClient();
            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeout.CancelAfter(350);
            await client.ConnectAsync(address, port, timeout.Token).ConfigureAwait(false);
            var banner = await TryReadBannerAsync(client, port, cancellationToken).ConfigureAwait(false);
            return (true, banner);
        }
        catch
        {
            return (false, null);
        }
    }

    private static async Task<string?> TryReadBannerAsync(TcpClient client, int port, CancellationToken cancellationToken)
    {
        try
        {
            var stream = client.GetStream();
            stream.ReadTimeout = 400;
            stream.WriteTimeout = 400;

            if (port is 80 or 8080)
            {
                var request = Encoding.ASCII.GetBytes("HEAD / HTTP/1.0\r\nHost: localhost\r\nConnection: close\r\n\r\n");
                await stream.WriteAsync(request, cancellationToken).ConfigureAwait(false);
            }

            if (!stream.DataAvailable)
            {
                await Task.Delay(150, cancellationToken).ConfigureAwait(false);
            }

            if (!stream.DataAvailable)
            {
                return null;
            }

            var buffer = new byte[256];
            var read = await stream.ReadAsync(buffer, cancellationToken).ConfigureAwait(false);
            if (read <= 0)
            {
                return null;
            }

            var text = Encoding.ASCII.GetString(buffer, 0, read)
                .Replace('\r', ' ')
                .Replace('\n', ' ')
                .Trim();
            return text.Length == 0 ? null : text;
        }
        catch
        {
            return null;
        }
    }

    private static async Task<string?> TryResolveAsync(IPAddress address, CancellationToken cancellationToken)
    {
        try
        {
            var lookup = Dns.GetHostEntryAsync(address);
            var completed = await Task.WhenAny(lookup, Task.Delay(500, cancellationToken)).ConfigureAwait(false);
            if (completed != lookup)
            {
                return null;
            }

            var entry = await lookup.ConfigureAwait(false);
            return string.IsNullOrWhiteSpace(entry.HostName) ? null : entry.HostName;
        }
        catch
        {
            return null;
        }
    }
}
