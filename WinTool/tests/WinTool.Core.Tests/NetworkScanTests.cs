using System.Net;
using WinTool.Core.Network;

namespace WinTool.Core.Tests;

public class NetworkScanTests
{
    [Fact]
    public void ParseCidr_ComputesNetworkFromHostAddress()
    {
        var subnet = SubnetCalculator.ParseCidr("192.168.10.20/24");
        Assert.Equal("192.168.10.0", subnet.Network.ToString());
        Assert.Equal(24, subnet.PrefixLength);
        Assert.Equal("192.168.10.0/24", subnet.Cidr);
    }

    [Theory]
    [InlineData("10.1.2.3", true)]
    [InlineData("172.16.0.1", true)]
    [InlineData("172.31.255.254", true)]
    [InlineData("192.168.0.10", true)]
    [InlineData("127.0.0.1", true)]
    [InlineData("8.8.8.8", false)]
    [InlineData("1.1.1.1", false)]
    [InlineData("172.15.0.1", false)]
    [InlineData("172.32.0.1", false)]
    public void IsPrivateIpv4_RecognizesRfc1918AndLoopback(string address, bool expected)
    {
        Assert.Equal(expected, SubnetCalculator.IsPrivateIpv4(IPAddress.Parse(address)));
    }

    [Fact]
    public void ResolveTargetSubnet_RefusesPublicCidr()
    {
        var request = new ScanRequest { Cidr = "8.8.8.0/24" };
        var ex = Assert.Throws<InvalidOperationException>(() => LocalNetworkScanner.ResolveTargetSubnet(request));
        Assert.Contains("not a private IPv4 range", ex.Message);
    }

    [Fact]
    public void ScanArgumentParser_ReadsCidrJsonAndTimeout()
    {
        var request = ScanArgumentParser.Parse(["--json", "--timeout", "250", "192.168.1.0/24"]);
        Assert.True(request.Json);
        Assert.Equal(250, request.TimeoutMs);
        Assert.Equal("192.168.1.0/24", request.Cidr);
        Assert.True(request.CheckPorts);
    }

    [Fact]
    public void ScanArgumentParser_RejectsUnknownOption()
    {
        Assert.Throws<ArgumentException>(() => ScanArgumentParser.Parse(["--explode"]));
    }

    [Fact]
    public void ArpTable_ParsesLinuxProcFile()
    {
        const string table = """
            IP address       HW type     Flags       HW address            Mask     Device
            172.30.0.1       0x1         0x2         36:45:f0:20:e3:de     *        enp0s3
            172.30.0.9       0x1         0x0         00:00:00:00:00:00     *        enp0s3
            """;

        var parsed = ArpTable.ParseLinuxProcArp(table);
        Assert.Equal("36:45:f0:20:e3:de", parsed["172.30.0.1"]);
        Assert.False(parsed.ContainsKey("172.30.0.9"));
    }

    [Fact]
    public void OuiLookup_LabelsKnownAndLocalMacs()
    {
        Assert.Equal("QEMU/KVM", OuiLookup.VendorFor("52:54:00:12:34:56"));
        Assert.Equal("Locally administered", OuiLookup.VendorFor("82:2b:38:3d:bc:d0"));
        Assert.Null(OuiLookup.VendorFor("00:11:22:33:44:55"));
    }

    [Fact]
    public void ScanReportFormatter_PrintsTableAndJson()
    {
        var host = new DiscoveredHost(
            IPAddress.Parse("192.168.1.10"),
            "printer.local",
            true,
            [new OpenPortInfo(80, "HTTP", null)],
            "00:11:22:33:44:55",
            null,
            1.5,
            true);
        var report = new ScanReport("192.168.1.0/24", "eth0", IPAddress.Parse("192.168.1.20"), [host], []);

        var table = ScanReportFormatter.FormatTable(report);
        Assert.Contains("192.168.1.10", table);
        Assert.Contains("printer.local", table);
        Assert.Contains("80/HTTP", table);

        var json = ScanReportFormatter.FormatJson(report);
        Assert.Contains("\"ip\": \"192.168.1.10\"", json);
        Assert.Contains("\"hostname\": \"printer.local\"", json);
    }

    [Fact]
    public async Task ScanInventory_DryRunDoesNotProbe()
    {
        var scanner = new LocalNetworkScanner();
        var report = await scanner.ScanInventoryAsync(new ScanRequest { Cidr = "192.168.50.0/24", DryRun = true });
        Assert.Equal("192.168.50.0/24", report.Cidr);
        Assert.Empty(report.Hosts);
        Assert.Contains(report.Warnings, w => w.Contains("not attached"));
    }
}
