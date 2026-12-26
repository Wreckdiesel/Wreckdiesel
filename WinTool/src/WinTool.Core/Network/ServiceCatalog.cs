namespace WinTool.Core.Network;

public static class ServiceCatalog
{
    private static readonly Dictionary<int, string> Services = new()
    {
        [20] = "FTP data",
        [21] = "FTP",
        [22] = "SSH",
        [23] = "Telnet",
        [25] = "SMTP",
        [53] = "DNS",
        [67] = "DHCP",
        [68] = "DHCP",
        [80] = "HTTP",
        [110] = "POP3",
        [123] = "NTP",
        [135] = "MS RPC",
        [137] = "NetBIOS name",
        [138] = "NetBIOS datagram",
        [139] = "NetBIOS session",
        [143] = "IMAP",
        [161] = "SNMP",
        [389] = "LDAP",
        [443] = "HTTPS",
        [445] = "SMB",
        [465] = "SMTPS",
        [587] = "SMTP submission",
        [993] = "IMAPS",
        [995] = "POP3S",
        [1433] = "SQL Server",
        [1521] = "Oracle",
        [3306] = "MySQL",
        [3389] = "RDP",
        [5432] = "PostgreSQL",
        [5900] = "VNC",
        [5985] = "WinRM",
        [5986] = "WinRM HTTPS",
        [8080] = "HTTP alternate",
        [8443] = "HTTPS alternate"
    };

    public static readonly int[] CommonPorts =
    [
        21, 22, 23, 25, 53, 80, 110, 135, 139, 143, 443, 445, 993, 995,
        1433, 3306, 3389, 5432, 5900, 5985, 8080, 8443
    ];

    public static IReadOnlyList<int> PortsFor(PortScanProfile profile) =>
        profile == PortScanProfile.WellKnown
            ? Enumerable.Range(1, 1024).ToArray()
            : CommonPorts;

    public static string NameFor(int port) =>
        Services.TryGetValue(port, out var name) ? name : "Unknown";
}
