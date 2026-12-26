using WinTool.Core.Network;

namespace WinTool.Cli;

public static class Program
{
    public static async Task<int> Main(string[] args)
    {
        try
        {
            var request = ScanArgumentParser.Parse(args);
            if (request.Help)
            {
                Console.WriteLine(ScanArgumentParser.HelpText);
                return 0;
            }

            if (request.ListSubnets)
            {
                Console.Write(ScanReportFormatter.FormatSubnetList(SubnetCalculator.GetLocalIpv4Subnets()));
                return 0;
            }

            var scanner = new LocalNetworkScanner();
            var report = await scanner.ScanInventoryAsync(
                request,
                new Progress<string>(message =>
                {
                    if (!request.Json && !request.DryRun)
                    {
                        Console.Error.WriteLine(message);
                    }
                })).ConfigureAwait(false);

            if (request.DryRun)
            {
                var subnet = LocalNetworkScanner.ResolveTargetSubnet(request);
                Console.Write(ScanReportFormatter.FormatDryRun(report, SubnetCalculator.HostCount(subnet)));
                return 0;
            }

            Console.Write(request.Json
                ? ScanReportFormatter.FormatJson(report)
                : ScanReportFormatter.FormatTable(report));
            if (request.Json)
            {
                Console.WriteLine();
            }

            return 0;
        }
        catch (Exception ex) when (ex is ArgumentException or InvalidOperationException)
        {
            Console.Error.WriteLine(ex.Message);
            return 2;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
