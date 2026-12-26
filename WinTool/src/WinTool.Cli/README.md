# WinTool local network scanner

CLI inventory of live hosts on this computer's private IPv4 subnet.

## Run

From `WinTool/`:

```bash
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj -- --json
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj -- --cidr 192.168.1.0/24
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj -- --list
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj -- --dry-run
```

The scanner defaults to the current private subnet, prints a table, and can emit JSON with `--json`. Public ranges are refused.

It uses ping, reverse DNS, the neighbor/ARP cache, and a short TCP check of common ports. MAC addresses come from the local neighbor cache after those probes, so extra privileges are usually unnecessary. Vendor names come from a small built-in OUI table.
