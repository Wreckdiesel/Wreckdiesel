using System.Net;

namespace WinTool.Core.Network;

public sealed class LocalSubnet
{
    public LocalSubnet(string interfaceName, IPAddress address, IPAddress mask, IPAddress network, IPAddress broadcast, int prefixLength)
    {
        InterfaceName = interfaceName;
        Address = address;
        Mask = mask;
        Network = network;
        Broadcast = broadcast;
        PrefixLength = prefixLength;
    }

    public string InterfaceName { get; }
    public IPAddress Address { get; }
    public IPAddress Mask { get; }
    public IPAddress Network { get; }
    public IPAddress Broadcast { get; }
    public int PrefixLength { get; }

    public string Cidr => $"{Network}/{PrefixLength}";
}

public sealed class OpenPortInfo
{
    public OpenPortInfo(int port, string service, string? banner)
    {
        Port = port;
        Service = service;
        Banner = banner;
    }

    public int Port { get; }
    public string Service { get; }
    public string? Banner { get; }
}

public sealed class DiscoveredHost
{
    public DiscoveredHost(IPAddress address, string? hostName, bool pingReplied, IReadOnlyList<OpenPortInfo> openPorts)
        : this(address, hostName, pingReplied, openPorts, null, null, null, pingReplied)
    {
    }

    public DiscoveredHost(
        IPAddress address,
        string? hostName,
        bool pingReplied,
        IReadOnlyList<OpenPortInfo> openPorts,
        string? macAddress,
        string? vendor,
        double? latencyMs,
        bool seenOnLan)
    {
        Address = address;
        HostName = hostName;
        PingReplied = pingReplied;
        OpenPorts = openPorts;
        MacAddress = macAddress;
        Vendor = vendor;
        LatencyMs = latencyMs;
        SeenOnLan = seenOnLan;
    }

    public IPAddress Address { get; }
    public string? HostName { get; }
    public bool PingReplied { get; }
    public IReadOnlyList<OpenPortInfo> OpenPorts { get; }
    public string? MacAddress { get; }
    public string? Vendor { get; }
    public double? LatencyMs { get; }
    public bool SeenOnLan { get; }
}

public sealed class ScanReport
{
    public ScanReport(string cidr, string? interfaceName, IPAddress? localAddress, IReadOnlyList<DiscoveredHost> hosts, IReadOnlyList<string> warnings)
    {
        Cidr = cidr;
        InterfaceName = interfaceName;
        LocalAddress = localAddress;
        Hosts = hosts;
        Warnings = warnings;
    }

    public string Cidr { get; }
    public string? InterfaceName { get; }
    public IPAddress? LocalAddress { get; }
    public IReadOnlyList<DiscoveredHost> Hosts { get; }
    public IReadOnlyList<string> Warnings { get; }
}

public sealed class ScanRequest
{
    public string? Cidr { get; init; }
    public bool Json { get; init; }
    public bool CheckPorts { get; init; } = true;
    public bool ListSubnets { get; init; }
    public bool DryRun { get; init; }
    public bool Help { get; init; }
    public int TimeoutMs { get; init; } = 400;
}

public enum PortScanProfile
{
    Common,
    WellKnown
}
