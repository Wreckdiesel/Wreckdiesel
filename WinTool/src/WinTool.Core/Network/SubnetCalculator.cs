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
}
