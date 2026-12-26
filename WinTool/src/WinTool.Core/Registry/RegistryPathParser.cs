using System.Text.RegularExpressions;

namespace WinTool.Core.Registry;

public static class RegistryPathParser
{
    private static readonly Regex Quoted = new("^\"([^\"]+)\"", RegexOptions.Compiled);
    private static readonly Regex UnquotedExe = new(@"^([A-Za-z]:\\[^,]+?\.(?:exe|dll|bat|cmd|msi|com|scr))", RegexOptions.Compiled | RegexOptions.IgnoreCase);

    public static string? ExtractPath(string? raw)
    {
        if (string.IsNullOrWhiteSpace(raw))
        {
            return null;
        }

        var value = Environment.ExpandEnvironmentVariables(raw.Trim());
        if (value.StartsWith("msiexec", StringComparison.OrdinalIgnoreCase) ||
            value.StartsWith("\"msiexec", StringComparison.OrdinalIgnoreCase))
        {
            return null;
        }

        var quoted = Quoted.Match(value);
        if (quoted.Success)
        {
            return StripIconIndex(quoted.Groups[1].Value);
        }

        var exe = UnquotedExe.Match(value);
        if (exe.Success)
        {
            return exe.Groups[1].Value;
        }

        if (value.Length >= 3 && char.IsLetter(value[0]) && value[1] == ':' && (value[2] == '\\' || value[2] == '/'))
        {
            var comma = value.IndexOf(',');
            var path = comma > 0 ? value[..comma] : value;
            return StripIconIndex(path.Trim().Trim('"'));
        }

        return null;
    }

    private static string StripIconIndex(string path)
    {
        var comma = path.LastIndexOf(',');
        if (comma > 2 && int.TryParse(path[(comma + 1)..], out _))
        {
            return path[..comma];
        }

        return path;
    }
}
