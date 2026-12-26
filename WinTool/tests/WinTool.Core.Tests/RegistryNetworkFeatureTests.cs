using System.Net;
using System.Net.Sockets;
using WinTool.Core.Disk;
using WinTool.Core.Features;
using WinTool.Core.Network;
using WinTool.Core.Registry;
using WinTool.Core.Safety;

namespace WinTool.Core.Tests;

public class RegistryNetworkFeatureTests
{
    [Theory]
    [InlineData(@"C:\Program Files\App\app.exe", @"C:\Program Files\App\app.exe")]
    [InlineData(@"""C:\Program Files\App\app.exe"" /uninstall", @"C:\Program Files\App\app.exe")]
    [InlineData(@"C:\Program Files\App\app.exe,0", @"C:\Program Files\App\app.exe")]
    [InlineData(@"msiexec.exe /x {GUID}", null)]
    public void RegistryPathParser_ExtractsFilesystemPaths(string raw, string? expected)
    {
        Assert.Equal(expected, RegistryPathParser.ExtractPath(raw));
    }

    [Fact]
    public void RegistryScanner_ReportsMissingTargets()
    {
        var inventory = new FakeInventory();
        inventory.Startup.Add(new RegistryValueRecord(
            RegistryHiveKind.CurrentUser,
            @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run",
            "OldApp",
            @"C:\Missing\old.exe",
            "Startup"));
        inventory.Startup.Add(new RegistryValueRecord(
            RegistryHiveKind.CurrentUser,
            @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run",
            "GoodApp",
            @"C:\Windows\notepad.exe",
            "Startup"));

        var scanner = new RegistryScanner(inventory, new FakePaths(@"C:\Windows\notepad.exe"));
        var issues = scanner.Scan();

        Assert.Single(issues);
        Assert.Equal(@"C:\Missing\old.exe", issues[0].MissingPath);
    }

    [Fact]
    public void SubnetCalculator_ComputesNetworkAndHosts()
    {
        var subnet = SubnetCalculator.FromAddress("eth0", IPAddress.Parse("192.168.10.20"), IPAddress.Parse("255.255.255.0"));
        Assert.Equal("192.168.10.0", subnet.Network.ToString());
        Assert.Equal("192.168.10.255", subnet.Broadcast.ToString());
        Assert.Equal(24, subnet.PrefixLength);

        var hosts = SubnetCalculator.EnumerateHosts(subnet);
        Assert.Equal(254, hosts.Count);
        Assert.Equal("192.168.10.1", hosts[0].ToString());
        Assert.Equal("192.168.10.254", hosts[^1].ToString());
    }

    [Fact]
    public void SubnetCalculator_RejectsHugeSubnets()
    {
        var subnet = SubnetCalculator.FromAddress("eth0", IPAddress.Parse("10.0.0.5"), IPAddress.Parse("255.255.0.0"));
        Assert.Throws<InvalidOperationException>(() => SubnetCalculator.EnumerateHosts(subnet));
    }

    [Fact]
    public void SubnetCalculator_AllowsLoopbackAndRejectsRemote()
    {
        var local = new[]
        {
            SubnetCalculator.FromAddress("eth0", IPAddress.Parse("192.168.1.10"), IPAddress.Parse("255.255.255.0"))
        };

        Assert.True(SubnetCalculator.IsOnLocalSubnet(IPAddress.Loopback, local));
        Assert.True(SubnetCalculator.IsOnLocalSubnet(IPAddress.Parse("192.168.1.50"), local));
        Assert.False(SubnetCalculator.IsOnLocalSubnet(IPAddress.Parse("8.8.8.8"), local));
    }

    [Fact]
    public async Task LocalNetworkScanner_RefusesRemoteAddresses()
    {
        var scanner = new LocalNetworkScanner();
        await Assert.ThrowsAsync<InvalidOperationException>(() =>
            scanner.ProbeHostAsync(IPAddress.Parse("1.1.1.1"), [80]));
    }

    [Fact]
    public async Task LocalNetworkScanner_FindsOpenLoopbackPort()
    {
        var listener = new TcpListener(IPAddress.Loopback, 0);
        listener.Start();
        var port = ((IPEndPoint)listener.LocalEndpoint).Port;
        var accept = listener.AcceptTcpClientAsync();

        try
        {
            var scanner = new LocalNetworkScanner();
            var host = await scanner.ProbeHostAsync(IPAddress.Loopback, [port]);
            Assert.NotNull(host);
            Assert.Contains(host!.OpenPorts, p => p.Port == port);
        }
        finally
        {
            listener.Stop();
            try { (await accept).Dispose(); } catch { /* listener stopped */ }
        }
    }

    [Fact]
    public void ServiceCatalog_NamesCommonPorts()
    {
        Assert.Equal("HTTPS", ServiceCatalog.NameFor(443));
        Assert.Equal("SMB", ServiceCatalog.NameFor(445));
        Assert.Contains(22, ServiceCatalog.CommonPorts);
    }

    [Fact]
    public void WindowsFeatureParser_ReadsDismTable()
    {
        const string table = """
            Deployment Image Servicing and Management tool
            Version: 10.0.0.0

            Feature Name | State
            -------------------------------------------------------------------------------
            NetFx3 | Disabled
            Microsoft-Windows-Subsystem-Linux | Enabled
            """;

        var features = WindowsFeatureService.ParseFeatureTable(table);
        Assert.Equal(2, features.Count);
        Assert.Contains(features, f => f.Name == "NetFx3" && !f.IsEnabled);
        Assert.Contains(features, f => f.Name == "Microsoft-Windows-Subsystem-Linux" && f.IsEnabled);
    }

    [Fact]
    public async Task WindowsOnlyActions_RefuseOnLinux()
    {
        if (OperatingSystem.IsWindows())
        {
            return;
        }

        var confirm = new ScriptedConfirmation(true);
        var trim = await new SsdTrimService(confirm).TrimAsync("C:");
        var compact = await new RegistryCompactor(confirm, new RegistryBackup()).CompactAsync();
        var features = await new WindowsFeatureService(confirm).SetEnabledAsync(new WindowsFeature("NetFx3", "Disabled"), true);

        Assert.True(trim.RequiresWindows);
        Assert.True(compact.RequiresWindows);
        Assert.True(features.RequiresWindows);
        Assert.Empty(confirm.Requests);
    }
}
