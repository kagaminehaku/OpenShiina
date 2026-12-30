// The schemes that open a game's archives, for a game whose .exe is not in GameMap (renamed, or a
// version GARbro-Mod does not list): every scheme with keys is tried on a few files of each
// archive whose first bytes are known once decoded (S25 pictures "S25\0", Ogg "OggS", RIFF WAVE).
// The index of an archive does not depend on a game's whole key (its ShiinaImage), so an archive
// that opens proves little: the files must come out right. Schemes that differ only in what those
// first bytes do not reach (the DecodeBin's date, for one) all pass: the player then asks.

using OpenShiina.Archives;
using OpenShiina.IO;

namespace OpenShiina.Game;

public static class SchemeDetector
{
    /// <summary>A scheme that decoded the files tried: its name, and how many came out right of how many.</summary>
    public readonly record struct Candidate(string Name, int Right, int Tried);

    // Files a scheme is tried on: per archive, the first few with a known start, in the smallest
    // archives first (their indexes are the quickest to decode) until FilesInAll were tried
    private const int FilesPerArchive = 3, FilesInAll = 6;

    /// <summary>
    /// The schemes that decode every file tried in <paramref name="folder"/>, best first (empty
    /// when none does, or the folder has no archives of keyed WARC versions).
    /// </summary>
    public static List<Candidate> Detect(string folder, CancellationToken cancel = default)
    {
        var views = Archives(folder);
        try
        {
            return Detect(views, cancel);
        }
        finally
        {
            foreach (var v in views)
                v.Dispose();
        }
    }

    /// <summary>
    /// The scheme the .exe tells (FormatManager.SchemeForArchive) for the archives in
    /// <paramref name="folder"/>: as it is when it decodes them, and when no scheme does. Another
    /// release of the game can have the same .exe name and other keys (Cleavage of 2005, engine
    /// v2.33, and its v2.37 releases): then a copy with the keys of the first scheme that decodes
    /// them, under the name of the one told, which is what the .exe, the saves and the translations
    /// go by.
    /// </summary>
    public static EncryptionScheme Fitting(EncryptionScheme told, string folder)
    {
        var views = Archives(folder);
        try
        {
            // (archives without keys: every scheme opens them; none with a known start: nothing tells)
            if (views.Count == 0 || WarcOpener.ArchiveVersion(views[0].Name) is { } version && WarcOpener.NeedsNoScheme(version))
                return told;
            var trial = Try(told, views);
            if (trial.Decodes || trial is { Opened: > 0, Tried: 0 })
                return told;
            foreach (var candidate in Detect(views, default))
                if (FormatManager.Instance.GetScheme(candidate.Name) is { } found)
                    return found.Named(told);
            return told;
        }
        finally
        {
            foreach (var v in views)
                v.Dispose();
        }
    }

    /// <summary>The folder's .WAR files, the smallest first (none when one cannot be read).</summary>
    private static List<ArcView> Archives(string folder)
    {
        var views = new List<ArcView>();
        if (!Directory.Exists(folder))
            return views;
        try
        {
            foreach (var path in Directory.EnumerateFiles(folder).Where(f => f.EndsWith(".war", StringComparison.OrdinalIgnoreCase))
                         .OrderBy(f => new FileInfo(f).Length).ToList())
                views.Add(new ArcView(path));
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            foreach (var v in views)
                v.Dispose();
            views.Clear();
        }
        return views;
    }

    private static List<Candidate> Detect(List<ArcView> views, CancellationToken cancel)
    {
        var results = new List<Candidate>();
        foreach (var scheme in FormatManager.Instance.KnownSchemes)
        {
            cancel.ThrowIfCancellationRequested();
            if (Try(scheme, views) is { Decodes: true } trial)
                results.Add(new Candidate(scheme.Name, trial.Right, trial.Tried));
        }
        return results.OrderByDescending(c => c.Tried).ThenBy(c => c.Name, StringComparer.OrdinalIgnoreCase).ToList();
    }

    /// <summary>What came of a scheme on the archives: how many of them it opened, the files tried and right.</summary>
    private readonly record struct Trial(int Opened, int Right, int Tried)
    {
        public bool Decodes => Tried > 0 && Right == Tried;
    }

    /// <summary>The scheme on a few files of the archives, up to the first archive with one that came out wrong.</summary>
    private static Trial Try(EncryptionScheme scheme, List<ArcView> views)
    {
        int opened = 0, right = 0, tried = 0;
        foreach (var view in views)
        {
            if (tried >= FilesInAll)
                break;
            WarcArchive? archive;
            try
            {
                archive = WarcOpener.TryOpen(view, scheme);
            }
            catch (Exception e) when (e is not OperationCanceledException)
            {
                archive = null;
            }
            if (archive == null)
                continue;
            opened++;
            int here = 0;
            foreach (var entry in archive.Entries)
            {
                if (KnownStart(entry.Name) is not { } start)
                    continue;
                tried++;
                try
                {
                    var bytes = WarcOpener.OpenEntry(archive, entry);
                    if (bytes.AsSpan().StartsWith(start))
                        right++;
                }
                catch (Exception e) when (e is not OperationCanceledException)
                {
                    // a wrong key: the file does not unpack
                }
                if (++here >= FilesPerArchive)
                    break;
            }
            // a file that came out wrong: no need to go on
            if (right < tried)
                break;
        }
        return new Trial(opened, right, tried);
    }

    /// <summary>The first bytes a file of that name has once decoded, or null for one without such a start.</summary>
    private static byte[]? KnownStart(string name) => Path.GetExtension(name).ToLowerInvariant() switch
    {
        ".s25" => "S25\0"u8.ToArray(),
        ".ogg" => "OggS"u8.ToArray(),
        ".wav" => "RIFF"u8.ToArray(),
        _ => null,
    };
}
