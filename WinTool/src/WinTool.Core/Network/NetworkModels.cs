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
    {
        Address = address;
        HostName = hostName;
        PingReplied = pingReplied;
        OpenPorts = openPorts;
    }

    public IPAddress Address { get; }
    public string? HostName { get; }
    public bool PingReplied { get; }
    public IReadOnlyList<OpenPortInfo> OpenPorts { get; }
}

public enum PortScanProfile
{
    Common,
    WellKnown
}
