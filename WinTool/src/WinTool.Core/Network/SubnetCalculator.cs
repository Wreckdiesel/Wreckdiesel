using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;

namespace WinTool.Core.Network;

public static class SubnetCalculator
{
    public const int MaxHostsToScan = 1024;

    public static IReadOnlyList<LocalSubnet> GetLocalIpv4Subnets()
    {
        var subnets = new List<LocalSubnet>();
        foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
        {
            if (nic.OperationalStatus != OperationalStatus.Up)
            {
                continue;
            }

            if (nic.NetworkInterfaceType is NetworkInterfaceType.Loopback)
            {
                continue;
            }

            foreach (var unicast in nic.GetIPProperties().UnicastAddresses)
            {
                if (unicast.Address.AddressFamily != AddressFamily.InterNetwork || unicast.IPv4Mask is null)
                {
                    continue;
                }

                subnets.Add(FromAddress(nic.Name, unicast.Address, unicast.IPv4Mask));
            }
        }

        return subnets;
    }

    public static LocalSubnet ParseCidr(string cidr, string interfaceName = "explicit")
    {
        if (string.IsNullOrWhiteSpace(cidr))
        {
            throw new ArgumentException("CIDR is required.", nameof(cidr));
        }

        var parts = cidr.Trim().Split('/');
        if (parts.Length != 2 || !IPAddress.TryParse(parts[0], out var address) || address.AddressFamily != AddressFamily.InterNetwork)
        {
            throw new ArgumentException($"'{cidr}' is not an IPv4 CIDR such as 192.168.1.0/24.");
        }

        if (!int.TryParse(parts[1], out var prefix) || prefix is < 0 or > 32)
        {
            throw new ArgumentException($"'{cidr}' has an invalid prefix length.");
        }

        var mask = PrefixToMask(prefix);
        return FromAddress(interfaceName, address, mask);
    }

    public static bool IsPrivateIpv4(IPAddress address)
    {
        if (address.AddressFamily != AddressFamily.InterNetwork)
        {
            return false;
        }

        var bytes = address.GetAddressBytes();
        if (bytes[0] == 10)
        {
            return true;
        }

        if (bytes[0] == 172 && bytes[1] >= 16 && bytes[1] <= 31)
        {
            return true;
        }

        if (bytes[0] == 192 && bytes[1] == 168)
        {
            return true;
        }

        return IPAddress.IsLoopback(address);
    }

    public static bool IsPrivateSubnet(LocalSubnet subnet) =>
        IsPrivateIpv4(subnet.Network) && IsPrivateIpv4(subnet.Address);

    public static LocalSubnet? GetPreferredLocalPrivateSubnet()
    {
        var privateSubnets = GetLocalIpv4Subnets()
            .Where(IsPrivateSubnet)
            .ToList();
        if (privateSubnets.Count == 0)
        {
            return null;
        }

        var gatewayInterfaces = GetDefaultGatewayInterfaceNames();
        var preferred = privateSubnets.FirstOrDefault(s =>
            gatewayInterfaces.Contains(s.InterfaceName) && HostCount(s) <= MaxHostsToScan);
        if (preferred is not null)
        {
            return preferred;
        }

        return privateSubnets.FirstOrDefault(s => HostCount(s) <= MaxHostsToScan) ?? privateSubnets[0];
    }

    public static int HostCount(LocalSubnet subnet)
    {
        var network = ToUInt(subnet.Network);
        var broadcast = ToUInt(subnet.Broadcast);
        if (broadcast <= network + 1)
        {
            return 0;
        }

        var count = broadcast - network - 1;
        return count > int.MaxValue ? int.MaxValue : (int)count;
    }

    public static IPAddress PrefixToMask(int prefixLength)
    {
        if (prefixLength is < 0 or > 32)
        {
            throw new ArgumentOutOfRangeException(nameof(prefixLength));
        }

        var mask = prefixLength == 0 ? 0u : uint.MaxValue << (32 - prefixLength);
        return FromUInt(mask);
    }

    public static LocalSubnet FromAddress(string interfaceName, IPAddress address, IPAddress mask)
    {
        var ip = ToUInt(address);
        var maskBits = ToUInt(mask);
        var network = ip & maskBits;
        var broadcast = network | ~maskBits;
        var prefix = CountBits(maskBits);
        return new LocalSubnet(
            interfaceName,
            address,
            mask,
            FromUInt(network),
            FromUInt(broadcast),
            prefix);
    }

    public static IReadOnlyList<IPAddress> EnumerateHosts(LocalSubnet subnet)
    {
        var network = ToUInt(subnet.Network);
        var broadcast = ToUInt(subnet.Broadcast);
        if (broadcast <= network + 1)
        {
            return Array.Empty<IPAddress>();
        }

        var count = broadcast - network - 1;
        if (count > MaxHostsToScan)
        {
            throw new InvalidOperationException(
                $"Subnet {subnet.Cidr} has {count} hosts. WinTool only inventories local subnets with at most {MaxHostsToScan} hosts.");
        }

        var hosts = new List<IPAddress>((int)count);
        for (var current = network + 1; current < broadcast; current++)
        {
            hosts.Add(FromUInt(current));
        }

        return hosts;
    }

    public static bool IsOnLocalSubnet(IPAddress address, IEnumerable<LocalSubnet> subnets)
    {
        if (IPAddress.IsLoopback(address))
        {
            return true;
        }

        var value = ToUInt(address);
        foreach (var subnet in subnets)
        {
            var network = ToUInt(subnet.Network);
            var broadcast = ToUInt(subnet.Broadcast);
            if (value >= network && value <= broadcast)
            {
                return true;
            }
        }

        return false;
    }

    internal static uint ToUInt(IPAddress address)
    {
        var bytes = address.GetAddressBytes();
        if (BitConverter.IsLittleEndian)
        {
            Array.Reverse(bytes);
        }

        return BitConverter.ToUInt32(bytes, 0);
    }

    internal static IPAddress FromUInt(uint value)
    {
        var bytes = BitConverter.GetBytes(value);
        if (BitConverter.IsLittleEndian)
        {
            Array.Reverse(bytes);
        }

        return new IPAddress(bytes);
    }

    private static int CountBits(uint mask)
    {
        var count = 0;
        while (mask != 0)
        {
            count += (int)(mask & 1);
            mask >>= 1;
        }

        return count;
    }

    private static HashSet<string> GetDefaultGatewayInterfaceNames()
    {
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
        {
            if (nic.OperationalStatus != OperationalStatus.Up)
            {
                continue;
            }

            var hasGateway = nic.GetIPProperties().GatewayAddresses.Any(g =>
                g.Address.AddressFamily == AddressFamily.InterNetwork &&
                !g.Address.Equals(IPAddress.Any));
            if (hasGateway)
            {
                names.Add(nic.Name);
            }
        }

        return names;
    }
}
