// New releases from GitHub: the latest release of OpenShiina's repository (its API's
// releases/latest), newer than this build when its tag is, and its package for this platform: the
// Windows zip, the Linux tar.gz or the Android APK. Only builds of a release look (AppVersion.IsRelease:
// not "-dev" ones), when the setting CheckGitHub is on, and a release the user skipped is not shown
// again.
//
// Installing it: on Android the system's installer takes the APK (PlayerPlatform.InstallPackage).
// On Windows and Linux the program is one file (PublishSingleFile) with Formats.Json and the
// licences beside it: the package is unpacked into the player folder's update\, the running
// program renamed to <name>.old (both systems allow renaming a program that runs), the new files
// put in its folder and the new program started; the .old is deleted at the next start. A folder
// the player may not write in (Program Files) leaves everything as it was: the release's page opens
// instead. Before the files move, every assembly the program can reach is loaded: a single-file
// program reads an assembly it has not loaded yet from the file at its path, which by then is the
// new release's (0.9.1.1 to 0.9.2 on Linux: "Could not load file or assembly 'System.IO.Pipes'" as
// Process.Start began, with the new files already in place).

using System.Diagnostics;
using System.Formats.Tar;
using System.IO.Compression;
using System.Reflection;
using System.Text.Json;
using OpenShiina.Game;

namespace OpenShiina.App;

/// <summary>A newer release: its version, what changed, its page, and its package for this platform.</summary>
public sealed record ReleaseInfo(string Version, string Notes, string Page, string PackageUrl, string PackageName, long PackageSize);

public static class AppUpdater
{
    /// <summary>The newer release, or null (none, none for this platform, offline, or not a release's build).</summary>
    public static async Task<ReleaseInfo?> CheckAsync(CancellationToken cancel = default)
    {
        if (!AppVersion.IsRelease)
            return null;
        try
        {
            using var request = new HttpRequestMessage(HttpMethod.Get, $"https://api.github.com/repos/{SharedTranslations.Repository}/releases/latest");
            request.Headers.Accept.ParseAdd("application/vnd.github+json");
            using var response = await SharedTranslations.Http.SendAsync(request, cancel);
            if (!response.IsSuccessStatusCode)
                return null;
            using var json = JsonDocument.Parse(await response.Content.ReadAsStringAsync(cancel));
            var root = json.RootElement;
            string tag = root.GetProperty("tag_name").GetString() ?? "";
            if (!AppVersion.IsNewer(tag))
                return null;
            string suffix = PackageSuffix();
            foreach (var asset in root.GetProperty("assets").EnumerateArray())
            {
                string name = asset.GetProperty("name").GetString() ?? "";
                if (name.StartsWith("OpenShiina-", StringComparison.Ordinal) && name.EndsWith(suffix, StringComparison.Ordinal))
                    return new ReleaseInfo(tag.TrimStart('v'), root.GetProperty("body").GetString() ?? "", root.GetProperty("html_url").GetString() ?? "",
                        asset.GetProperty("browser_download_url").GetString() ?? "", name, asset.GetProperty("size").GetInt64());
            }
        }
        catch (Exception e) when (e is HttpRequestException or TaskCanceledException or JsonException or KeyNotFoundException or InvalidOperationException)
        {
        }
        return null;
    }

    /// <summary>
    /// The end of this platform's package's name. Windows on ARM and Apple Silicon Macs get their
    /// ARM64 builds, also when an x64 build runs emulated there (the system's processor, not the process's).
    /// </summary>
    private static string PackageSuffix() =>
        OperatingSystem.IsAndroid() ? "-android.apk"
        : OperatingSystem.IsWindows()
            ? (System.Runtime.InteropServices.RuntimeInformation.OSArchitecture == System.Runtime.InteropServices.Architecture.Arm64
                ? "-windows-arm64.zip" : "-windows-x64.zip")
        : OperatingSystem.IsMacOS()
            ? (System.Runtime.InteropServices.RuntimeInformation.OSArchitecture == System.Runtime.InteropServices.Architecture.Arm64
                ? "-macos-arm64.tar.gz" : "-macos-x64.tar.gz")
        : "-linux-x64.tar.gz";

    /// <summary>
    /// Downloads the release's package and installs it: true when the new program was started
    /// (the caller then quits) or the system's installer took it; false when it cannot be done
    /// here (the caller opens the release's page). <paramref name="progress"/> gets the bytes so far.
    /// </summary>
    public static async Task<bool> InstallAsync(ReleaseInfo release, IProgress<long>? progress = null, CancellationToken cancel = default)
    {
        string folder = Path.Combine(PlayerFolders.Root, "update");
        if (Directory.Exists(folder))
            Directory.Delete(folder, recursive: true);
        Directory.CreateDirectory(folder);
        string package = Path.Combine(folder, release.PackageName);
        using (var response = await SharedTranslations.Http.GetAsync(release.PackageUrl, HttpCompletionOption.ResponseHeadersRead, cancel))
        {
            response.EnsureSuccessStatusCode();
            await using var from = await response.Content.ReadAsStreamAsync(cancel);
            await using var to = File.Create(package);
            var buffer = new byte[1 << 16];
            long done = 0;
            for (int n; (n = await from.ReadAsync(buffer, cancel)) > 0; )
            {
                await to.WriteAsync(buffer.AsMemory(0, n), cancel);
                done += n;
                progress?.Report(done);
            }
        }
        if (new FileInfo(package).Length != release.PackageSize)
            throw new InvalidDataException($"{release.PackageName} did not come whole");
        if (PlayerPlatform.InstallPackage is { } install)
            return install(package);
        LoadEverything();
        if (OperatingSystem.IsMacOS())
            return await Task.Run(() => ReplaceMacApp(package, Path.Combine(folder, "files")), cancel);
        return await Task.Run(() => ReplaceProgram(package, Path.Combine(folder, "files")), cancel);
    }

    /// <summary>
    /// Loads every assembly the program and Process reference, and theirs, so that nothing is read
    /// from the program's file once the new release's has taken its path (starting the new program,
    /// quitting). One that cannot load (another system's) is passed over.
    /// </summary>
    private static void LoadEverything()
    {
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var pending = new Stack<Assembly>();
        foreach (var root in new[] { Assembly.GetEntryAssembly(), typeof(AppUpdater).Assembly, typeof(Process).Assembly,
                     typeof(ZipFile).Assembly, typeof(TarFile).Assembly })
            if (root != null && seen.Add(root.GetName().Name ?? ""))
                pending.Push(root);
        foreach (var loaded in AppDomain.CurrentDomain.GetAssemblies())
            if (seen.Add(loaded.GetName().Name ?? ""))
                pending.Push(loaded);
        while (pending.TryPop(out var assembly))
        {
            foreach (var name in assembly.GetReferencedAssemblies())
            {
                if (!seen.Add(name.Name ?? ""))
                    continue;
                try
                {
                    pending.Push(Assembly.Load(name));
                }
                catch (Exception e) when (e is FileNotFoundException or FileLoadException or BadImageFormatException)
                {
                }
            }
        }
    }

    /// <summary>
    /// macOS: swaps the entire running .app bundle with the unpacked one so the bundle's code
    /// signature stays intact, then launches the new app with open -n. Returns false when not
    /// running from a writable .app (e.g. App Translocation or a read-only folder).
    /// </summary>
    private static bool ReplaceMacApp(string package, string unpacked)
    {
        if (CurrentMacAppBundle() is not { } bundle || bundle.Contains("/AppTranslocation/", StringComparison.Ordinal))
            return false;
        Directory.CreateDirectory(unpacked);
        if (!RunTool("/usr/bin/tar", "-xzf", package, "-C", unpacked))
            return false;
        string? newBundle = Directory.EnumerateDirectories(unpacked, "*.app", SearchOption.AllDirectories)
            .FirstOrDefault(d => Directory.Exists(Path.Combine(d, "Contents", "MacOS")));
        if (newBundle == null)
            return false;
        string old = bundle + ".old";
        try
        {
            if (Directory.Exists(old))
                Directory.Delete(old, recursive: true);
            Directory.Move(bundle, old);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            return false;
        }
        try
        {
            if (!RunTool("/bin/mv", newBundle, bundle))
                throw new IOException("Could not move the updated application bundle into place.");
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            if (!Directory.Exists(bundle) && Directory.Exists(old))
                Directory.Move(old, bundle);
            return false;
        }
        var open = new ProcessStartInfo("/usr/bin/open") { UseShellExecute = false };
        open.ArgumentList.Add("-n");
        open.ArgumentList.Add(bundle);
        Process.Start(open);
        return true;
    }

    private static string? CurrentMacAppBundle()
    {
        if (Environment.ProcessPath is not { } program)
            return null;
        string? macOs = Path.GetDirectoryName(program);
        string? contents = macOs != null ? Path.GetDirectoryName(macOs) : null;
        string? bundle = contents != null ? Path.GetDirectoryName(contents) : null;
        return Path.GetFileName(macOs) == "MacOS" && Path.GetFileName(contents) == "Contents"
            && bundle != null && bundle.EndsWith(".app", StringComparison.OrdinalIgnoreCase)
            ? bundle : null;
    }

    private static bool RunTool(string fileName, params string[] arguments)
    {
        var start = new ProcessStartInfo(fileName) { UseShellExecute = false };
        foreach (var arg in arguments)
            start.ArgumentList.Add(arg);
        using var process = Process.Start(start);
        if (process == null)
            return false;
        process.WaitForExit();
        return process.ExitCode == 0;
    }

    /// <summary>
    /// Puts a new file in the program's folder, never written into the one there: the C++ engine's
    /// library stays loaded once a game was played, and Windows refuses to write into it, while
    /// elsewhere its code changed under the running program, which crashed as it quit. On Windows, and
    /// for the program itself, the old file is moved aside (".old") first; else the new one is written
    /// beside it, then renamed over it.
    /// </summary>
    private static void PutFile(string from, string to, bool isProgram, List<string> aside)
    {
        if (!OperatingSystem.IsWindows() && !isProgram)
        {
            File.Copy(from, to + ".new", overwrite: true);
            File.Move(to + ".new", to, overwrite: true);
            return;
        }
        if (File.Exists(to))
        {
            File.Move(to, to + ".old", overwrite: true);
            aside.Add(to);
        }
        File.Copy(from, to);
    }

    /// <summary>The desktop: the package's files in place of the running program's, the new program started.</summary>
    private static bool ReplaceProgram(string package, string unpacked)
    {
        string? program = Environment.ProcessPath;
        if (program == null)
            return false;
        string here = Path.GetDirectoryName(program)!, name = Path.GetFileName(program);
        if (package.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
            ZipFile.ExtractToDirectory(package, unpacked, overwriteFiles: true);
        else
        {
            using var gz = new GZipStream(File.OpenRead(package), CompressionMode.Decompress);
            Directory.CreateDirectory(unpacked);
            TarFile.ExtractToDirectory(gz, unpacked, overwriteFiles: true);
        }
        // (the tar.gz holds a folder, OpenShiina/, the zip the files themselves)
        string? from = Directory.EnumerateFiles(unpacked, name, SearchOption.AllDirectories).FirstOrDefault();
        if (from == null)
            return false;
        string source = Path.GetDirectoryName(from)!;
        var aside = new List<string>();
        try
        {
            foreach (var file in Directory.EnumerateFiles(source))
                PutFile(file, Path.Combine(here, Path.GetFileName(file)), Path.GetFileName(file) == name, aside);
            if (!OperatingSystem.IsWindows())
                File.SetUnixFileMode(program, File.GetUnixFileMode(program + ".old"));
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            // The old files back: a new program beside the old engine would not ask to update again
            foreach (var file in aside)
                TryFile(() => File.Move(file + ".old", file, overwrite: true));
            return false;
        }
        // (the program, still running, and on Windows the engine when it is loaded: CleanUp, the next time)
        foreach (var file in aside.Where(f => f != program))
            TryFile(() => File.Delete(file + ".old"));
        Process.Start(new ProcessStartInfo(program) { UseShellExecute = false, WorkingDirectory = here });
        return true;
    }

    private static void TryFile(Action action)
    {
        try
        {
            action();
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
        }
    }

    /// <summary>
    /// Windows: the updater of 0.9.2.1 and before, once a game was played, put the new program in place
    /// but not the engine, which was loaded. The package it unpacked is still there: its engine is put in
    /// now, when this program is the package's.
    /// </summary>
    private static void FinishUpdate(string unpacked)
    {
        if (!OperatingSystem.IsWindows() || Environment.ProcessPath is not { } program)
            return;
        string newProgram = Path.Combine(unpacked, Path.GetFileName(program)), newEngine = Path.Combine(unpacked, "openshiina_engine.dll"),
            engine = Path.Combine(Path.GetDirectoryName(program)!, "openshiina_engine.dll");
        if (File.Exists(newProgram) && File.Exists(newEngine) && File.Exists(engine)
            && new FileInfo(newProgram).Length == new FileInfo(program).Length
            && !File.ReadAllBytes(newEngine).AsSpan().SequenceEqual(File.ReadAllBytes(engine)))
            PutFile(newEngine, engine, isProgram: false, []);
    }

    /// <summary>At the start: the program and the engine an update replaced are deleted, and the downloaded package.</summary>
    public static void CleanUp()
    {
        try
        {
            if (OperatingSystem.IsMacOS() && CurrentMacAppBundle() is { } bundle && Directory.Exists(bundle + ".old"))
                Directory.Delete(bundle + ".old", recursive: true);
            if (Environment.ProcessPath is { } program)
                foreach (var name in new[] { Path.GetFileName(program), "openshiina_engine.dll" })
                    File.Delete(Path.Combine(Path.GetDirectoryName(program)!, name + ".old"));
            string folder = Path.Combine(PlayerFolders.Root, "update");
            FinishUpdate(Path.Combine(folder, "files"));
            if (Directory.Exists(folder))
                Directory.Delete(folder, recursive: true);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            // (the old program can still be running for a moment: next time)
        }
    }
}
