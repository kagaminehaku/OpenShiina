using OpenShiina.Game;

// ScnTools fingerprint [--check] <folder>...: text.tsv's originals as their fingerprints (Fingerprint
// in ScenarioText.cs) in every translation under the folders, for the tables shared in the
// repository (shared-translations/), which hold no lines of the games. names.tsv, strings.tsv and
// the other columns stay as they are. --check changes nothing and fails when a text.tsv still holds
// a line.
static class TranslationFingerprints
{
    public static int Run(string[] args)
    {
        bool check = args.Length > 0 && args[0] == "--check";
        var folders = check ? args[1..] : args;
        if (folders.Length == 0)
        {
            Console.Error.WriteLine("ScnTools fingerprint [--check] <folder>...");
            return 2;
        }
        int tables = 0, lines = 0, left = 0;
        foreach (var root in folders)
            foreach (var file in Directory.EnumerateFiles(root, TranslationTables.TextTable, SearchOption.AllDirectories).Order(StringComparer.Ordinal))
            {
                string folder = Path.GetDirectoryName(file)!;
                var table = TranslationTables.ReadFolder(folder);
                int raw = table.Lines.Count(l => l.Original.Length > 0 && !Fingerprint.Is(l.Original));
                tables++;
                if (raw == 0)
                    continue;
                if (check)
                {
                    Console.WriteLine($"{file}: {raw} lines of the game");
                    left += raw;
                    continue;
                }
                lines += table.FingerprintLines();
                table.WriteLines(folder);
                Console.WriteLine($"{file}: {raw} lines made fingerprints");
            }
        Console.WriteLine(check
            ? $"{tables} tables, {left} lines of the games in them"
            : $"{tables} tables, {lines} lines made fingerprints");
        return check && left > 0 ? 1 : 0;
    }
}
