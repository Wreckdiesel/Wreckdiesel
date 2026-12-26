namespace WinTool.Core.Network;

public static class ScanArgumentParser
{
    public const string HelpText =
        """
        WinTool local network scanner

        Discover live hosts on this computer's private IPv4 subnet and print
        IP, hostname, MAC, vendor, latency, and a short set of common TCP ports.

        Usage:
          wintool-scan [options] [cidr]

        Options:
          --cidr CIDR     Scan this private IPv4 CIDR (default: current private subnet)
          --json          Print JSON instead of a table
          --no-ports      Skip the common TCP port check
          --timeout MS    Ping and connect timeout in milliseconds (default 400)
          --list          List local IPv4 subnets and exit
          --dry-run       Resolve the target subnet without probing hosts
          --help          Show this help

        Safety:
          Defaults to the current private subnet. Public ranges are refused.
          The scan uses ping, the neighbor cache, reverse DNS, and ordinary TCP
          connects. It does not try credentials, exploits, or stealth scans.
        """;

    public static ScanRequest Parse(IReadOnlyList<string> args)
    {
        string? cidr = null;
        var json = false;
        var checkPorts = true;
        var list = false;
        var dryRun = false;
        var help = false;
        var timeoutMs = 400;

        for (var i = 0; i < args.Count; i++)
        {
            var arg = args[i];
            switch (arg)
            {
                case "-h":
                case "--help":
                    help = true;
                    break;
                case "--json":
                    json = true;
                    break;
                case "--no-ports":
                    checkPorts = false;
                    break;
                case "--list":
                    list = true;
                    break;
                case "--dry-run":
                    dryRun = true;
                    break;
                case "--cidr":
                    cidr = RequireValue(args, ref i, "--cidr");
                    break;
                case "--timeout":
                    var rawTimeout = RequireValue(args, ref i, "--timeout");
                    if (!int.TryParse(rawTimeout, out timeoutMs) || timeoutMs <= 0)
                    {
                        throw new ArgumentException("--timeout must be a positive integer number of milliseconds.");
                    }

                    break;
                default:
                    if (arg.StartsWith('-'))
                    {
                        throw new ArgumentException($"Unknown option '{arg}'. Use --help for usage.");
                    }

                    if (cidr is not null)
                    {
                        throw new ArgumentException("Only one CIDR can be scanned at a time.");
                    }

                    cidr = arg;
                    break;
            }
        }

        return new ScanRequest
        {
            Cidr = cidr,
            Json = json,
            CheckPorts = checkPorts,
            ListSubnets = list,
            DryRun = dryRun,
            Help = help,
            TimeoutMs = timeoutMs
        };
    }

    private static string RequireValue(IReadOnlyList<string> args, ref int index, string option)
    {
        if (index + 1 >= args.Count)
        {
            throw new ArgumentException($"{option} requires a value.");
        }

        index++;
        return args[index];
    }
}
