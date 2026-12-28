using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text.RegularExpressions;

namespace WinTool.Core.Network;

/// <summary>
/// Reads the kernel neighbor cache and local interface MACs. Does not send raw
/// ARP frames, so it works without extra privileges after a ping or TCP probe.
/// </summary>
public static class ArpTable
{
    private static readonly Regex MacRegex = new(
        @"\b([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b",
        RegexOptions.Compiled);

    public static IReadOnlyDictionary<string, string> Read()
    {
        var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var pair in ReadLocalInterfaceMacs())
        {
            map[pair.Key] = pair.Value;
        }

        foreach (var pair in ReadNeighborCache())
        {
            map[pair.Key] = pair.Value;
        }

        return map;
    }

    public static string? Lookup(IPAddress address, IReadOnlyDictionary<string, string>? table = null)
    {
        table ??= Read();
        return table.TryGetValue(address.ToString(), out var mac) ? mac : null;
    }

    public static IReadOnlyDictionary<string, string> ParseLinuxProcArp(string contents)
    {
        var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        using var reader = new StringReader(contents);
        _ = reader.ReadLine();
        while (reader.ReadLine() is { } line)
        {
            var parts = line.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
            if (parts.Length < 4)
            {
                continue;
            }

            if (!IPAddress.TryParse(parts[0], out var ip) || ip.AddressFamily != AddressFamily.InterNetwork)
            {
                continue;
            }

            var flags = parts[2];
            if (flags is "0x0" or "0x00")
            {
                continue;
            }

            var mac = NormalizeMac(parts[3]);
            if (mac is null || mac == "00:00:00:00:00:00")
            {
                continue;
            }

            map[ip.ToString()] = mac;
        }

        return map;
    }

    public static IReadOnlyDictionary<string, string> ParseArpCommandOutput(string contents)
    {
        var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var raw in contents.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries))
        {
            var line = raw.Trim();
            var ipMatch = Regex.Match(line, @"\b(?:\d{1,3}\.){3}\d{1,3}\b");
            var macMatch = MacRegex.Match(line);
            if (!ipMatch.Success || !macMatch.Success)
            {
                continue;
            }

            if (!IPAddress.TryParse(ipMatch.Value, out var ip) || ip.AddressFamily != AddressFamily.InterNetwork)
            {
                continue;
            }

            var mac = NormalizeMac(macMatch.Value);
            if (mac is null || mac == "00:00:00:00:00:00")
            {
                continue;
            }

            map[ip.ToString()] = mac;
        }

        return map;
    }

    public static string? NormalizeMac(string? value)
    {
        if (string.IsNullOrWhiteSpace(value))
        {
            return null;
        }

        var hex = new string(value.Where(Uri.IsHexDigit).ToArray());
        if (hex.Length != 12)
        {
            return null;
        }

        return string.Join(":", Enumerable.Range(0, 6).Select(i => hex.Substring(i * 2, 2).ToLowerInvariant()));
    }

    private static Dictionary<string, string> ReadLocalInterfaceMacs()
    {
        var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
        {
            var mac = NormalizeMac(nic.GetPhysicalAddress().ToString());
            if (mac is null || mac == "00:00:00:00:00:00")
            {
                continue;
            }

            foreach (var unicast in nic.GetIPProperties().UnicastAddresses)
            {
                if (unicast.Address.AddressFamily == AddressFamily.InterNetwork)
                {
                    map[unicast.Address.ToString()] = mac;
                }
            }
        }

        return map;
    }

    private static Dictionary<string, string> ReadNeighborCache()
    {
        try
        {
            const string procArp = "/proc/net/arp";
            if (File.Exists(procArp))
            {
                return new Dictionary<string, string>(ParseLinuxProcArp(File.ReadAllText(procArp)), StringComparer.OrdinalIgnoreCase);
            }
        }
        catch
        {
            // Fall through to the arp command.
        }

        try
        {
            var output = RunArpCommand();
            if (!string.IsNullOrWhiteSpace(output))
            {
                return new Dictionary<string, string>(ParseArpCommandOutput(output), StringComparer.OrdinalIgnoreCase);
            }
        }
        catch
        {
            // Neighbor data is optional.
        }

        return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
    }

    private static string? RunArpCommand()
    {
        var fileName = OperatingSystem.IsWindows() ? "arp" : "arp";
        var arguments = OperatingSystem.IsWindows() ? "-a" : "-n";
        using var process = new System.Diagnostics.Process
        {
            StartInfo = new System.Diagnostics.ProcessStartInfo
            {
                FileName = fileName,
                Arguments = arguments,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false,
                CreateNoWindow = true
            }
        };

        if (!process.Start())
        {
            return null;
        }

        var output = process.StandardOutput.ReadToEnd();
        process.WaitForExit(2000);
        return output;
    }
}
