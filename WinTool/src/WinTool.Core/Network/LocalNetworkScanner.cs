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

    public static readonly int[] InventoryPorts = [22, 53, 80, 443, 445, 3389, 8080];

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
            if (SubnetCalculator.HostCount(subnet) > SubnetCalculator.MaxHostsToScan)
            {
                progress?.Report($"Skipping {subnet.InterfaceName} {subnet.Cidr}: more than {SubnetCalculator.MaxHostsToScan} hosts.");
                continue;
            }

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

    public async Task<ScanReport> ScanInventoryAsync(
        ScanRequest request,
        IProgress<string>? progress = null,
        CancellationToken cancellationToken = default)
    {
        var warnings = new List<string>();
        var subnet = ResolveTargetSubnet(request, warnings);
        var addresses = SubnetCalculator.EnumerateHosts(subnet);
        progress?.Report($"Scanning {subnet.Cidr} ({addresses.Count} addresses)...");

        if (request.DryRun)
        {
            return new ScanReport(subnet.Cidr, subnet.InterfaceName, subnet.Address, Array.Empty<DiscoveredHost>(), warnings);
        }

        var timeoutMs = Math.Clamp(request.TimeoutMs, 100, 5000);
        var pingResults = new Dictionary<string, (bool Replied, double? LatencyMs)>(StringComparer.Ordinal);
        using var throttle = new SemaphoreSlim(32);

        var pingTasks = addresses.Select(async address =>
        {
            await throttle.WaitAsync(cancellationToken).ConfigureAwait(false);
            try
            {
                var ping = await PingAsync(address, timeoutMs, cancellationToken).ConfigureAwait(false);
                lock (pingResults)
                {
                    pingResults[address.ToString()] = ping;
                }
            }
            finally
            {
                throttle.Release();
            }
        });

        await Task.WhenAll(pingTasks).ConfigureAwait(false);

        var arp = ArpTable.Read();
        var live = new HashSet<string>(StringComparer.Ordinal);
        foreach (var address in addresses)
        {
            var key = address.ToString();
            if (pingResults.TryGetValue(key, out var ping) && ping.Replied)
            {
                live.Add(key);
            }
            else if (arp.ContainsKey(key))
            {
                live.Add(key);
            }
        }

        if (SubnetCalculator.IsOnLocalSubnet(subnet.Address, [subnet]))
        {
            live.Add(subnet.Address.ToString());
        }

        var hosts = new List<DiscoveredHost>();
        var detailTasks = live.Select(async key =>
        {
            await throttle.WaitAsync(cancellationToken).ConfigureAwait(false);
            try
            {
                var address = IPAddress.Parse(key);
                pingResults.TryGetValue(key, out var ping);
                var ports = request.CheckPorts
                    ? await ProbeInventoryPortsAsync(address, timeoutMs, cancellationToken).ConfigureAwait(false)
                    : [];
                var hostName = await TryResolveAsync(address, cancellationToken).ConfigureAwait(false)
                    ?? LocalHostName(address);
                var mac = ArpTable.Lookup(address, arp) ?? ArpTable.Lookup(address);
                var vendor = OuiLookup.VendorFor(mac);
                return new DiscoveredHost(
                    address,
                    hostName,
                    ping.Replied,
                    ports,
                    mac,
                    vendor,
                    ping.LatencyMs,
                    true);
            }
            finally
            {
                throttle.Release();
            }
        });

        foreach (var host in await Task.WhenAll(detailTasks).ConfigureAwait(false))
        {
            progress?.Report($"Found {host.Address}");
            hosts.Add(host);
        }

        return new ScanReport(
            subnet.Cidr,
            subnet.InterfaceName,
            subnet.Address,
            hosts.OrderBy(h => SubnetCalculator.ToUInt(h.Address)).ToList(),
            warnings);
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

        var ping = await PingAsync(address, 400, cancellationToken).ConfigureAwait(false);
        var open = new List<OpenPortInfo>();
        var alive = ping.Replied;

        foreach (var port in ports)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var banner = await TryConnectAsync(address, port, 350, cancellationToken).ConfigureAwait(false);
            if (banner.Open)
            {
                open.Add(new OpenPortInfo(port, ServiceCatalog.NameFor(port), banner.Banner));
                alive = true;
            }
            else if (banner.Alive)
            {
                alive = true;
            }
        }

        if (!alive)
        {
            foreach (var port in DiscoveryPorts)
            {
                var probe = await TryConnectAsync(address, port, 350, cancellationToken).ConfigureAwait(false);
                if (probe.Open)
                {
                    alive = true;
                    if (ports.Contains(port) && open.All(p => p.Port != port))
                    {
                        open.Add(new OpenPortInfo(port, ServiceCatalog.NameFor(port), probe.Banner));
                    }
                }
                else if (probe.Alive)
                {
                    alive = true;
                }
            }

            if (!alive)
            {
                return null;
            }
        }

        var hostName = await TryResolveAsync(address, cancellationToken).ConfigureAwait(false)
            ?? LocalHostName(address);
        var mac = ArpTable.Lookup(address);
        return new DiscoveredHost(
            address,
            hostName,
            ping.Replied,
            open,
            mac,
            OuiLookup.VendorFor(mac),
            ping.LatencyMs,
            true);
    }

    public static LocalSubnet ResolveTargetSubnet(ScanRequest request, List<string>? warnings = null)
    {
        warnings ??= [];
        if (!string.IsNullOrWhiteSpace(request.Cidr))
        {
            var subnet = SubnetCalculator.ParseCidr(request.Cidr);
            if (!SubnetCalculator.IsPrivateSubnet(subnet))
            {
                throw new InvalidOperationException(
                    $"{subnet.Cidr} is not a private IPv4 range. This scanner only inventories RFC1918 or loopback networks.");
            }

            var local = SubnetCalculator.GetLocalIpv4Subnets();
            if (!local.Any(s => s.Network.Equals(subnet.Network) && s.PrefixLength == subnet.PrefixLength) &&
                !IPAddress.IsLoopback(subnet.Address))
            {
                warnings.Add($"{subnet.Cidr} is private but is not attached to this computer. Results may be empty.");
            }

            return subnet;
        }

        var preferred = SubnetCalculator.GetPreferredLocalPrivateSubnet()
            ?? throw new InvalidOperationException("No private IPv4 subnet was found on this computer.");

        if (!SubnetCalculator.IsPrivateSubnet(preferred))
        {
            throw new InvalidOperationException(
                $"Local subnet {preferred.Cidr} is not a private range. Pass an explicit private CIDR to scan.");
        }

        if (SubnetCalculator.HostCount(preferred) > SubnetCalculator.MaxHostsToScan)
        {
            throw new InvalidOperationException(
                $"Subnet {preferred.Cidr} has {SubnetCalculator.HostCount(preferred)} hosts. Scan a smaller CIDR with at most {SubnetCalculator.MaxHostsToScan} hosts.");
        }

        foreach (var extra in SubnetCalculator.GetLocalIpv4Subnets().Where(s => s.Cidr != preferred.Cidr))
        {
            if (SubnetCalculator.HostCount(extra) > SubnetCalculator.MaxHostsToScan)
            {
                warnings.Add($"Skipping {extra.InterfaceName} {extra.Cidr}: more than {SubnetCalculator.MaxHostsToScan} hosts.");
            }
        }

        return preferred;
    }

    private static async Task<IReadOnlyList<OpenPortInfo>> ProbeInventoryPortsAsync(
        IPAddress address,
        int timeoutMs,
        CancellationToken cancellationToken)
    {
        var open = new List<OpenPortInfo>();
        foreach (var port in InventoryPorts)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var probe = await TryConnectAsync(address, port, timeoutMs, cancellationToken).ConfigureAwait(false);
            if (probe.Open)
            {
                open.Add(new OpenPortInfo(port, ServiceCatalog.NameFor(port), probe.Banner));
            }
        }

        return open;
    }

    private static async Task<(bool Replied, double? LatencyMs)> PingAsync(
        IPAddress address,
        int timeoutMs,
        CancellationToken cancellationToken)
    {
        try
        {
            using var ping = new Ping();
            using var registration = cancellationToken.Register(() => ping.SendAsyncCancel());
            var reply = await ping.SendPingAsync(address, timeoutMs).ConfigureAwait(false);
            if (reply.Status == IPStatus.Success)
            {
                return (true, reply.RoundtripTime);
            }

            return (false, null);
        }
        catch
        {
            return (false, null);
        }
    }

    private static async Task<(bool Open, bool Alive, string? Banner)> TryConnectAsync(
        IPAddress address,
        int port,
        int timeoutMs,
        CancellationToken cancellationToken)
    {
        try
        {
            using var client = new TcpClient();
            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeout.CancelAfter(timeoutMs);
            await client.ConnectAsync(address, port, timeout.Token).ConfigureAwait(false);
            var banner = await TryReadBannerAsync(client, port, cancellationToken).ConfigureAwait(false);
            return (true, true, banner);
        }
        catch (SocketException ex) when (ex.SocketErrorCode == SocketError.ConnectionRefused)
        {
            return (false, true, null);
        }
        catch (Exception ex) when (ex is OperationCanceledException or SocketException or ObjectDisposedException)
        {
            if (ex is SocketException socket && socket.SocketErrorCode == SocketError.ConnectionRefused)
            {
                return (false, true, null);
            }

            return (false, false, null);
        }
        catch
        {
            return (false, false, null);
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

    private static string? LocalHostName(IPAddress address)
    {
        try
        {
            var local = SubnetCalculator.GetLocalIpv4Subnets();
            if (IPAddress.IsLoopback(address) || local.Any(s => s.Address.Equals(address)))
            {
                var name = Dns.GetHostName();
                return string.IsNullOrWhiteSpace(name) ? Environment.MachineName : name;
            }
        }
        catch
        {
            // Hostname is optional.
        }

        return null;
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
