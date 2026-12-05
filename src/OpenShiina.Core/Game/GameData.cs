// An installed game: every .WAR archive of the game folder, with files looked up the way the
// scripts name them ("e\ev01_00.S25", "v\KIR0001.ogv", ...). The directory prefix only tells the
// engine which archive to search, and the extension may differ from the stored one (scripts say
// "bgm16.ogg" for BGM16.OGV), so files are found by their stem. Loose files of the game folder
// (RIO.INI, movies) are found by their path. Names are matched without regard to case and with
// either slash, as on Windows, also where the file system cares (Linux, Android).

using System.IO;

namespace OpenShiina.Game;

public sealed class GameData : IDisposable
{
    public string Folder { get; }
    public string SchemeName { get; }

    private readonly List<WarcArchive> m_archives = new();
    private readonly Dictionary<string, List<(WarcArchive Archive, Entry Entry)>> m_byStem = new(StringComparer.OrdinalIgnoreCase);

    private GameData(string folder, string schemeName)
    {
        Folder = folder;
        SchemeName = schemeName;
    }

    /// <summary>Opens every archive of the game folder with <paramref name="scheme"/>.</summary>
    public static GameData Open(string folder, EncryptionScheme scheme)
    {
        var data = new GameData(folder, scheme.Name);
        try
        {
            foreach (var path in Directory.GetFiles(folder, "*.war", s_anyCase).OrderBy(p => p, StringComparer.OrdinalIgnoreCase))
            {
                var view = new ArcView(path);
                WarcArchive? warc;
                try
                {
                    warc = WarcOpener.TryOpen(view, scheme);
                }
                catch
                {
                    warc = null;
                }
                if (warc == null)
                {
                    view.Dispose();
                    continue;
                }
                data.m_archives.Add(warc);
                foreach (var entry in warc.Entries)
                {
                    string stem = Stem(entry.Name);
                    if (!data.m_byStem.TryGetValue(stem, out var list))
                        data.m_byStem[stem] = list = new();
                    list.Add((warc, entry));
                }
            }
        }
        catch
        {
            data.Dispose();
            throw;
        }
        foreach (var list in data.m_byStem.Values.Where(l => l.Count > 1))
            foreach (var (warc, _) in list)
                data.m_shared.Add(warc);
        if (data.m_archives.Count == 0)
            throw new InvalidDataException($"No archive in {folder} could be opened with the {scheme.Name} scheme.");
        // The engine mounts the archive RIO.INI names (Arc=) before the first script runs, so its
        // files come first: Libra of the Vampire Princess has two archives of scripts, _S and the
        // _S-B its RIO.INI names
        if (EngineIni(folder) is { } ini
            && System.Text.RegularExpressions.Regex.Match(Encodings.cp932.GetString(File.ReadAllBytes(ini)), @"(?im)^Arc=(.+)$")
                is { Success: true } arc)
            data.Mount(arc.Groups[1].Value.Trim(), true);
        return data;
    }

    private static readonly EnumerationOptions s_anyCase = new() { MatchCasing = MatchCasing.CaseInsensitive };

    /// <summary>The first .WAR archive of a game folder (by name, any case), or null.</summary>
    public static string? FindArchive(string folder) =>
        Directory.Exists(folder)
            ? Directory.GetFiles(folder, "*.war", s_anyCase).OrderBy(p => p, StringComparer.OrdinalIgnoreCase).FirstOrDefault()
            : null;

    /// <summary>
    /// The file a Windows-style relative path names under <paramref name="folder"/>, matching each
    /// part without regard to case; null when there is none or the path leaves the folder.
    /// </summary>
    public static string? ResolvePath(string folder, string path)
    {
        string current = folder;
        var parts = path.Split(['\\', '/'], StringSplitOptions.RemoveEmptyEntries);
        for (int i = 0; i < parts.Length; i++)
        {
            string part = parts[i];
            if (part is "." or ".." || part.Contains(':'))
                return null;
            string exact = Path.Combine(current, part);
            bool last = i == parts.Length - 1;
            if (last ? File.Exists(exact) : Directory.Exists(exact))
            {
                current = exact;
                continue;
            }
            if (!Directory.Exists(current))
                return null;
            string? match = (last ? Directory.EnumerateFiles(current) : Directory.EnumerateDirectories(current))
                .FirstOrDefault(p => Path.GetFileName(p).Equals(part, StringComparison.OrdinalIgnoreCase));
            if (match == null)
                return null;
            current = match;
        }
        return parts.Length > 0 ? current : null;
    }

    private static string Stem(string path) => Path.GetFileNameWithoutExtension(path.Replace('\\', '/').Trim());

    // The archives the scripts mounted (00DD) and have not unmounted since (00DF), in the order
    // mounted, after RIO.INI's Arc. The engine reads only from those, searching them in that order: a file in several
    // archives comes from the first mounted (Aneiro's START mounts its update ANEIRO_U1.WAR before
    // _G and _V, whose pictures and voices it replaces; Chiccha na Hanayome's scene replay mounts
    // CHIPPANA_E3.WAR, its own copies of the scenarios, in place of CHIPPANA_T.WAR). Replaced
    // whole, as other threads read it
    private volatile WarcArchive[] m_mounted = [];

    /// <summary>
    /// The scripts mount (00DD) or unmount (00DF) an archive, named by its file ("CHIPPANA_T.WAR").
    /// True when a file that is in more than one archive may now come from another.
    /// </summary>
    public bool Mount(string archive, bool mounted)
    {
        var warc = m_archives.FirstOrDefault(a => Path.GetFileName(a.File.Name).Equals(Path.GetFileName(archive.Trim()), StringComparison.OrdinalIgnoreCase));
        if (warc == null || m_mounted.Contains(warc) == mounted)
            return false;
        m_mounted = mounted ? [.. m_mounted, warc] : m_mounted.Where(a => a != warc).ToArray();
        return m_shared.Contains(warc);
    }

    // The archives with a file that another archive has too (by its stem)
    private readonly HashSet<WarcArchive> m_shared = [];

    /// <summary>
    /// Finds an entry by a script path: one with the path's extension, else one of
    /// <paramref name="extensions"/>, else any; of those, the one of the first mounted archive.
    /// </summary>
    private (WarcArchive Archive, Entry Entry)? Find(string path, params string[] extensions)
    {
        if (string.IsNullOrWhiteSpace(path) || !m_byStem.TryGetValue(Stem(path), out var list))
            return null;
        if (list.Count == 1)
            return list[0];
        string ext = Path.GetExtension(path.Trim());
        return Pick(list, c => Path.GetExtension(c.Entry.Name).Equals(ext, StringComparison.OrdinalIgnoreCase))
            ?? Pick(list, c => extensions.Any(e => Path.GetExtension(c.Entry.Name).Equals(e, StringComparison.OrdinalIgnoreCase)))
            ?? Pick(list, _ => true);
    }

    private (WarcArchive Archive, Entry Entry)? Pick(List<(WarcArchive Archive, Entry Entry)> list, Func<(WarcArchive Archive, Entry Entry), bool> match)
    {
        var mounted = m_mounted;
        (WarcArchive, Entry)? best = null;
        int bestOrder = int.MaxValue;
        foreach (var candidate in list)
            if (match(candidate))
            {
                int order = Array.IndexOf(mounted, candidate.Archive);
                order = order < 0 ? int.MaxValue - 1 : order;
                if (order < bestOrder)
                    (best, bestOrder) = (candidate, order);
            }
        return best;
    }

    /// <summary>A file of the archives by a script path, or null.</summary>
    public byte[]? Read(string path, params string[] extensions)
    {
        var found = Find(path, extensions);
        return found == null ? null : WarcOpener.OpenEntry(found.Value.Archive, found.Value.Entry);
    }

    /// <summary>The names of the archives' files with that extension (".TXT"), each once, in the archives' order.</summary>
    public IReadOnlyList<string> Names(string extension)
    {
        var names = new List<string>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var warc in m_archives)
            foreach (var entry in warc.Entries)
                if (Path.GetExtension(entry.Name).Equals(extension, StringComparison.OrdinalIgnoreCase) && seen.Add(entry.Name))
                    names.Add(entry.Name);
        return names;
    }

    /// <summary>The size <see cref="Read"/> gives for a script path, from the archive's index (nothing is decoded), or null.</summary>
    public long? Size(string path, params string[] extensions) => Find(path, extensions)?.Entry.UnpackedSize;

    /// <summary>
    /// The size of a file of one archive, named by its file ("BITCHES3_PA.WAR"; the same stem and
    /// extension as <see cref="Find"/> takes), or null when that archive is not open or does not
    /// have the file.
    /// </summary>
    public long? Size(string archive, string path)
    {
        if (string.IsNullOrWhiteSpace(path) || !m_byStem.TryGetValue(Stem(path), out var list))
            return null;
        string ext = Path.GetExtension(path.Trim());
        foreach (var (warc, entry) in list)
            if (Path.GetFileName(warc.File.Name).Equals(archive.Trim(), StringComparison.OrdinalIgnoreCase)
                && (ext.Length == 0 || Path.GetExtension(entry.Name).Equals(ext, StringComparison.OrdinalIgnoreCase)))
                return entry.UnpackedSize;
        return null;
    }

    /// <summary>
    /// The copy of the game's executable a game keeps in its archives under another name (Miko
    /// Dashi's X.WAV, Saimin Seikatsu's OGV.OGV: START compares its executable with it), found by
    /// what it is: a Windows executable (MZ, then PE). Entries of 64 KB to 16 MB are tried, those
    /// nearest <paramref name="exeSize"/> first (the executable in the game folder, when there is
    /// one), else those of the smallest archives; null when none is. Looked for once.
    /// </summary>
    public byte[]? ExecutableCopy(long? exeSize)
    {
        if (m_executableSearched)
            return m_executableCopy;
        m_executableSearched = true;
        var candidates = m_byStem.Values.SelectMany(l => l)
            .Where(c => c.Entry.UnpackedSize is >= 0x10000 and <= 0x1000000
                        && (exeSize is not { } n || c.Entry.UnpackedSize >= n / 2 && c.Entry.UnpackedSize <= n * 2))
            .OrderBy(c => exeSize is { } n ? Math.Abs(c.Entry.UnpackedSize - n) : c.Archive.Entries.Count())
            .Take(64);
        foreach (var (warc, entry) in candidates)
        {
            byte[]? data;
            try
            {
                data = WarcOpener.OpenEntry(warc, entry);
            }
            catch (Exception e) when (e is IOException or InvalidDataException)
            {
                continue;
            }
            if (data is { Length: > 0x40 } && data[0] == 'M' && data[1] == 'Z' && BitConverter.ToInt32(data, 0x3C) is int pe
                && pe > 0 && pe <= data.Length - 4 && data.AsSpan(pe, 4).SequenceEqual("PE\0\0"u8))
                return m_executableCopy = data;
        }
        return null;
    }

    private bool m_executableSearched;
    private byte[]? m_executableCopy;

    /// <summary>
    /// Where the scripts' translation\ is read from: null for the game folder's own, "" for none
    /// (the original chosen), else a folder of its own (a shared translation downloaded,
    /// SharedTranslations.FolderFor).
    /// </summary>
    public string? TranslationFolder { get; set; }

    /// <summary>Full path of a loose file of the game folder (movies: "mv\ev03a.mpg"), or null.</summary>
    public string? LooseFile(string path)
    {
        if (TranslationFolder != null && path.Length > 12 && path.StartsWith("translation", StringComparison.OrdinalIgnoreCase)
            && path[11] is '\\' or '/')
            return TranslationFolder.Length == 0 ? null : ResolveListed(TranslationFolder, path[12..]);
        return ResolveListed(Folder, path) ?? (path.Equals("RIO.INI", StringComparison.OrdinalIgnoreCase) ? EngineIni(Folder) : null);
    }

    // The folders of the game folder as first listed (their files and folders by name, any case):
    // the scripts ask for loose files all the time (every file read looks in translation\ first,
    // a missing one included), and listing a folder costs milliseconds on a phone's shared
    // storage. A folder is listed once a session: what is added later is seen the next time
    private readonly Dictionary<string, (Dictionary<string, string> Files, Dictionary<string, string> Folders)?> m_listings = new(StringComparer.Ordinal);

    private (Dictionary<string, string> Files, Dictionary<string, string> Folders)? Listing(string folder)
    {
        lock (m_listings)
        {
            if (m_listings.TryGetValue(folder, out var known))
                return known;
            (Dictionary<string, string>, Dictionary<string, string>)? listing = null;
            try
            {
                var files = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                var folders = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                foreach (var file in Directory.EnumerateFiles(folder))
                    files.TryAdd(Path.GetFileName(file), file);
                foreach (var sub in Directory.EnumerateDirectories(folder))
                    folders.TryAdd(Path.GetFileName(sub), sub);
                listing = (files, folders);
            }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException)
            {
                // Not there, or not readable: no files
            }
            m_listings[folder] = listing;
            return listing;
        }
    }

    /// <summary><see cref="ResolvePath"/> under <paramref name="root"/> (the game folder), from the folders' listings.</summary>
    private string? ResolveListed(string root, string path)
    {
        string current = root;
        var parts = path.Split(['\\', '/'], StringSplitOptions.RemoveEmptyEntries);
        for (int i = 0; i < parts.Length; i++)
        {
            string part = parts[i];
            if (part is "." or ".." || part.Contains(':') || Listing(current) is not { } listing)
                return null;
            var names = i == parts.Length - 1 ? listing.Files : listing.Folders;
            if (!names.TryGetValue(part, out var next))
                return null;
            current = next;
        }
        return parts.Length > 0 ? current : null;
    }

    /// <summary>
    /// The engine's settings in <paramref name="folder"/>: RIO.INI, or for older builds the .INI
    /// named as their .exe (Ao no Juuai's aoj.EXE reads aoj.INI): the .INI whose first section is
    /// the engine's ("[椎名里緒 v2.34]", or "[Rio Shiina v2.37]" as CC Hospital's CCH.ini names it),
    /// one named as an .exe first. Asked for as RIO.INI.
    /// </summary>
    public static string? EngineIni(string folder)
    {
        if (ResolvePath(folder, "RIO.INI") is { } rio)
            return rio;
        if (!Directory.Exists(folder))
            return null;
        var exes = Directory.GetFiles(folder, "*.exe", s_anyCase).Select(Path.GetFileNameWithoutExtension).ToHashSet(StringComparer.OrdinalIgnoreCase);
        return Directory.GetFiles(folder, "*.ini", s_anyCase)
            .Where(IsEngineIni)
            .OrderBy(p => exes.Contains(Path.GetFileNameWithoutExtension(p)) ? 0 : 1)
            .ThenBy(p => p, StringComparer.OrdinalIgnoreCase)
            .FirstOrDefault();
    }

    private static bool IsEngineIni(string path)
    {
        try
        {
            using var reader = new StreamReader(path, Encodings.cp932);
            for (string? line; (line = reader.ReadLine()) != null; )
            {
                line = line.Trim();
                if (line.Length != 0 && !line.StartsWith(';'))
                    return line.StartsWith("[椎名里緒", StringComparison.Ordinal)
                        || line.StartsWith("[Rio Shiina", StringComparison.OrdinalIgnoreCase);
            }
        }
        catch (IOException)
        {
        }
        return false;
    }

    public void Dispose()
    {
        foreach (var archive in m_archives)
            archive.Dispose();
        m_archives.Clear();
        m_byStem.Clear();
    }
}

/// <summary>
/// Where the player keeps its data: %AppData%\OpenShiina on Windows, ~/.config/OpenShiina on Linux,
/// ~/Library/Application Support/OpenShiina on macOS (or OPENSHIINA_DATA), with a folder per kind
/// and game ("scn/Oreimo Plus").
/// </summary>
public static class PlayerFolders
{
    public static string Root =>
        Environment.GetEnvironmentVariable("OPENSHIINA_DATA") is { Length: > 0 } root ? root
            : OperatingSystem.IsMacOS()
                ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Library", "Application Support", "OpenShiina")
                : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "OpenShiina");

    public static string For(string kind, string game)
    {
        string folder = Path.Combine(Root, kind, FolderName(game));
        // A folder made before under the name as the system took it (Android and Linux keep ':'
        // and the like) stays that game's while there is none under the new name, if anything
        // was written in it (Android's shared storage makes such a folder but no file in it)
        string before = Path.Combine(Root, kind, string.Concat(game.Select(c => Path.GetInvalidFileNameChars().Contains(c) ? '_' : c)));
        return before != folder && !Directory.Exists(folder) && Directory.Exists(before) && Directory.EnumerateFileSystemEntries(before).Any()
            ? before : folder;
    }

    /// <summary>
    /// A game's name as a folder name: characters a file name cannot hold on Windows (or on a FAT
    /// card, or in Android's shared storage, which refuses them) become '_' ("Re: Rem Plus" -> "Re_
    /// Rem Plus"), the same name on every system.
    /// </summary>
    public static string FolderName(string game) =>
        string.Concat(game.Select(c => c < ' ' || NotInNames.Contains(c) || Path.GetInvalidFileNameChars().Contains(c) ? '_' : c));

    private const string NotInNames = "\"*/:<>?\\|";
}
