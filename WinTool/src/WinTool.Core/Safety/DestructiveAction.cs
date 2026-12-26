namespace WinTool.Core.Safety;

public enum DestructiveAction
{
    DeleteFiles,
    MoveFiles,
    TrimSsd,
    RegistryClean,
    RegistryCompact,
    UninstallProgram,
    DisableWindowsFeature,
    EnableWindowsFeature
}
