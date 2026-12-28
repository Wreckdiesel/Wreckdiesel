using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace WinTool.Core.Network;

public static class ScanReportFormatter
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = true,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull,
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase
    };

    public static string FormatTable(ScanReport report)
    {
        var builder = new StringBuilder();
        builder.Append("Local network scan: ").Append(report.Cidr);
        if (!string.IsNullOrWhiteSpace(report.InterfaceName) && report.InterfaceName != "explicit")
        {
            builder.Append(" (").Append(report.InterfaceName);
            if (report.LocalAddress is not null)
            {
                builder.Append(", this host ").Append(report.LocalAddress);
            }

            builder.Append(')');
        }

        builder.AppendLine();
        foreach (var warning in report.Warnings)
        {
            builder.Append("Warning: ").AppendLine(warning);
        }

        builder.Append("Hosts up: ").Append(report.Hosts.Count).AppendLine();
        builder.AppendLine();

        var rows = report.Hosts.Select(h => new[]
        {
            h.Address.ToString(),
            string.IsNullOrWhiteSpace(h.HostName) ? "-" : h.HostName,
            string.IsNullOrWhiteSpace(h.MacAddress) ? "-" : h.MacAddress,
            string.IsNullOrWhiteSpace(h.Vendor) ? "-" : h.Vendor,
            FormatLatency(h),
            FormatPorts(h)
        }).ToList();

        var headers = new[] { "IP", "Hostname", "MAC", "Vendor", "RTT", "Ports" };
        var widths = headers.Select((header, i) => Math.Max(header.Length, rows.Count == 0 ? 0 : rows.Max(r => r[i].Length))).ToArray();

        builder.AppendLine(FormatRow(headers, widths));
        builder.AppendLine(FormatRow(widths.Select(w => new string('-', w)).ToArray(), widths));
        if (rows.Count == 0)
        {
            builder.AppendLine("(none)");
        }
        else
        {
            foreach (var row in rows)
            {
                builder.AppendLine(FormatRow(row, widths));
            }
        }

        return builder.ToString();
    }

    public static string FormatJson(ScanReport report)
    {
        var payload = new
        {
            subnet = report.Cidr,
            iface = report.InterfaceName,
            localAddress = report.LocalAddress?.ToString(),
            warnings = report.Warnings,
            hosts = report.Hosts.Select(h => new
            {
                ip = h.Address.ToString(),
                hostname = h.HostName,
                mac = h.MacAddress,
                vendor = h.Vendor,
                latencyMs = h.LatencyMs,
                ping = h.PingReplied,
                ports = h.OpenPorts.Select(p => new { port = p.Port, service = p.Service, banner = p.Banner })
            })
        };

        return JsonSerializer.Serialize(payload, JsonOptions);
    }

    public static string FormatSubnetList(IReadOnlyList<LocalSubnet> subnets)
    {
        if (subnets.Count == 0)
        {
            return "No active IPv4 subnets were found.";
        }

        var builder = new StringBuilder();
        builder.AppendLine("Local IPv4 subnets:");
        foreach (var subnet in subnets)
        {
            var flags = new List<string>();
            flags.Add(SubnetCalculator.IsPrivateSubnet(subnet) ? "private" : "non-private");
            var hosts = SubnetCalculator.HostCount(subnet);
            flags.Add($"{hosts} hosts");
            if (hosts > SubnetCalculator.MaxHostsToScan)
            {
                flags.Add("too large to scan");
            }

            builder.Append("  ")
                .Append(subnet.InterfaceName)
                .Append(' ')
                .Append(subnet.Address)
                .Append(" on ")
                .Append(subnet.Cidr)
                .Append(" (")
                .Append(string.Join(", ", flags))
                .AppendLine(")");
        }

        return builder.ToString();
    }

    public static string FormatDryRun(ScanReport report, int hostCount)
    {
        var builder = new StringBuilder();
        builder.Append("Dry run: would scan ").Append(report.Cidr);
        if (!string.IsNullOrWhiteSpace(report.InterfaceName) && report.InterfaceName != "explicit")
        {
            builder.Append(" on ").Append(report.InterfaceName);
        }

        builder.Append(" (").Append(hostCount).AppendLine(" addresses).");
        foreach (var warning in report.Warnings)
        {
            builder.Append("Warning: ").AppendLine(warning);
        }

        return builder.ToString();
    }

    private static string FormatLatency(DiscoveredHost host)
    {
        if (host.LatencyMs is null)
        {
            return host.PingReplied ? "yes" : "-";
        }

        return host.LatencyMs.Value < 1
            ? $"{host.LatencyMs.Value:0.00} ms"
            : $"{host.LatencyMs.Value:0.0} ms";
    }

    private static string FormatPorts(DiscoveredHost host)
    {
        if (host.OpenPorts.Count == 0)
        {
            return "-";
        }

        return string.Join(", ", host.OpenPorts.Select(p => $"{p.Port}/{p.Service}"));
    }

    private static string FormatRow(IReadOnlyList<string> cells, IReadOnlyList<int> widths)
    {
        return string.Join("  ", cells.Select((cell, i) => cell.PadRight(widths[i])));
    }
}
