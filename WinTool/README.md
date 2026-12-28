# WinTool

WinTool is a first-version Windows desktop maintenance app. It uses a native WPF UI and a .NET 8 core library.

The GitHub profile README at the repository root is unchanged.

## Features

- **Disk:** scan and clean known junk folders, find duplicate files, organize a folder by type, list large files, TRIM an SSD
- **Registry:** scan leftover uninstall, startup, App Paths, and SharedDLL entries; clean selected leftovers; compact hive copies
- **Local network:** inventory hosts on this computer's IPv4 subnets, with hostname, MAC, vendor, latency, and open TCP ports
- **Programs:** list installed programs and start a vendor uninstaller
- **Windows features:** list optional features and enable or disable them with DISM

## Safety

- Every destructive action shows a preview and requires an explicit confirmation. Cancel is the default button.
- User-file deletes (duplicates and large files) are marked as such in the confirmation dialog.
- Duplicate cleanup always keeps at least one copy of each group.
- Junk cleanup only deletes files under the folders that were scanned.
- Registry clean and compact create backups under `%LOCALAPPDATA%\WinTool\Backups` before changing anything. If backup fails, the change does not run.
- This first version writes compacted registry hive copies. It does not replace live `SYSTEM` or `SOFTWARE` hives.
- The network scanner is a local admin inventory. It defaults to this computer's private IPv4 subnet, refuses public ranges, uses ping, the neighbor cache, and ordinary TCP connections, and does not try credentials, exploits, stealth scans, or remote control.

## Build

### Windows

1. Install the [.NET 8 SDK](https://dotnet.microsoft.com/download/dotnet/8.0).
2. From this folder:

```powershell
dotnet build WinTool.sln
dotnet test WinTool.sln
dotnet run --project src\WinTool.App\WinTool.App.csproj
```

The app requests administrator rights because TRIM, DISM, machine-wide uninstall, and HKLM registry work need elevation.

### Linux (this cloud environment)

The .NET 8 SDK can restore, build, and test the solution here, including the WPF project through `EnableWindowsTargeting`.

```bash
dotnet build WinTool.sln
dotnet test tests/WinTool.Core.Tests/WinTool.Core.Tests.csproj
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj
dotnet run --project src/WinTool.Cli/WinTool.Cli.csproj -- --json
```

The CLI scanner (`wintool-scan`) lists live hosts on the current private IPv4 subnet. Pass `--cidr` for another private range, `--list` to show local subnets, and `--dry-run` to resolve the target without probing. Public ranges are refused. See `src/WinTool.Cli/README.md`.

The WPF window cannot run on Linux. Live disk junk cleanup of Windows folders, registry, TRIM, DISM, program uninstall, and Windows elevation all need a Windows machine.

## What still needs a Windows machine

- Launching the WPF UI and clicking through each page
- UAC / administrator manifest behavior
- Scanning and cleaning real Windows temp, Recycle Bin, and update-cache folders
- SSD detection and `Optimize-Volume -ReTrim`
- Reading and cleaning the live registry, plus hive backup with `reg save`
- Writing compacted hives with `RegSaveKeyEx`
- Listing and uninstalling real programs
- Listing, enabling, and disabling Windows features with DISM
- A local-subnet scan against a real Windows LAN (the CLI scanner can run on Linux)

Core logic that can be checked on Linux includes confirmation gates, duplicate detection, organize/large-file scans, subnet math, loopback port inventory, registry leftover detection with fake data, and DISM table parsing.
