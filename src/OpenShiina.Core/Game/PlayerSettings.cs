// The players' settings: settings.json in the player folder (PlayerFolders.Root), shared by both
// players, each counting from the next game started: how often the engine runs a frame (the
// game's pace or the screen's), how the picture is scaled to the window (PictureScaling), the
// game controller, the frame rate, and for bug reports perf.log. The environment variables of
// earlier versions (OPENSHIINA_JOYPAD, _PERF) still win over them, for tests.

using System.IO;
using System.Text.Json;
using System.Text.Json.Serialization;
using OpenShiina.Localization;

namespace OpenShiina.Game;

/// <summary>The players' colours (OpenShiina.App/PlayerTheme.cs); Shiina is the logo's.</summary>
public enum AppTheme
{
    /// <summary>The logo's: the book's wine red, its gold lock, the pages' cream, on a dark ground.</summary>
    Shiina,

    /// <summary>The same light: wine-red ink on cream pages.</summary>
    Parchment,

    /// <summary>Plain dark greys, the red only for what is chosen.</summary>
    Graphite,

    /// <summary>Graphite's light counterpart: plain white and light greys.</summary>
    White,

    /// <summary>White or Graphite as the system's own colours are, light or dark, changing with them.</summary>
    System,
}

/// <summary>How often the engine runs a frame.</summary>
public enum FramePacing
{
    /// <summary>The game's own pace, as the engine keeps it: up to 60 frames a second, longer when the scripts sleep (002A); the window draws only new pictures.</summary>
    Game,
    /// <summary>A frame for every refresh of the screen (smoother on a fast screen; a 240 Hz one runs the scripts four times as often).</summary>
    Display,
}

/// <summary>When the shared translations downloaded are brought up to date (SharedTranslations).</summary>
public enum TranslationUpdates
{
    /// <summary>As soon as they change on GitHub, in the background.</summary>
    Automatic,
    /// <summary>Only on a network that is not charged by the amount (Wi-Fi); else the game's "…" says an update is there.</summary>
    Unmetered,
    /// <summary>Never by themselves: the game's "…" says an update is there.</summary>
    Ask,
}

public sealed class PlayerSettings
{
    /// <summary>The player looks on GitHub for a newer release and for translations of the games (SharedTranslations).</summary>
    public bool CheckGitHub { get; set; } = true;

    /// <summary>When downloaded translations are updated; on phones only on Wi-Fi by default.</summary>
    [JsonConverter(typeof(JsonStringEnumConverter<TranslationUpdates>))]
    public TranslationUpdates TranslationUpdates { get; set; } = OperatingSystem.IsAndroid() ? TranslationUpdates.Unmetered : TranslationUpdates.Automatic;

    /// <summary>
    /// How large a translation's letters are drawn (SkiaFonts.TranslationScale), in percent of the
    /// size that fills the game font's cell, for the games without one of their own (TranslationTextSizes).
    /// </summary>
    public int TranslationTextSize { get; set; } = 100;

    /// <summary>The size of a translation's letters chosen for one game while it played (Aa, Alt + / -), by the game's name.</summary>
    public Dictionary<string, int> TranslationTextSizes { get; set; } = new();

    /// <summary>A release the player was told not to mention again ("0.8.9").</summary>
    public string SkippedRelease { get; set; } = "";

    [JsonConverter(typeof(JsonStringEnumConverter<FramePacing>))]
    public FramePacing FramePacing { get; set; } = FramePacing.Game;

    /// <summary>How the game's picture is scaled to the window (PictureScaling): FSR 1 sharpened by default, as on the Switch.</summary>
    [JsonConverter(typeof(JsonStringEnumConverter<Scaling>))]
    public Scaling Scaling { get; set; } = Scaling.Fsr;

    /// <summary>The language of the players' own screens (Localization.Languages): a code ("en", "vi"...), or empty for the device's.</summary>
    public string Language { get; set; } = "";

    /// <summary>The players' colours, applied at once.</summary>
    [JsonConverter(typeof(JsonStringEnumConverter<AppTheme>))]
    public AppTheme Theme { get; set; } = AppTheme.Shiina;

    /// <summary>The library's games in the order of their names, not the one played last first.</summary>
    public bool LibraryByName { get; set; }

    /// <summary>The memory for the archives' decoded files (FileCachePresets).</summary>
    [JsonConverter(typeof(JsonStringEnumConverter<FileCacheSize>))]
    public FileCacheSize FileCache { get; set; } = FileCacheSize.Auto;

    /// <summary>FSR's sharpening (RCAS): 0 none, 1 to 10 more and more (10: AMD's strongest, 0 stops).</summary>
    public int FsrSharpness { get; set; } = 8;

    /// <summary>
    /// Every game stands still while its window is behind another (ScnVm.PauseInBackground); off,
    /// as its RIO.INI says (Background=1: it goes on, sound included; eight of the eleven).
    /// </summary>
    public bool PauseInBackground { get; set; } = true;

    /// <summary>The scripts see the first joystick or gamepad (the games' own RIO.INI turns it off).</summary>
    public bool GameController { get; set; } = true;

    /// <summary>Frames a second and the slowest frame: in the window's title, on phones over the game.</summary>
    public bool ShowFrameRate { get; set; } = true;

    /// <summary>
    /// The engine's GPU mode on Vulkan (os_set "gpu"): the routines a graphics card does faster than
    /// the processor (some games' zooms) on it, an integrated one first. Nothing without a Vulkan driver.
    /// </summary>
    public bool GpuMode { get; set; }

    /// <summary>perf.log in the save folder: every second where the time went.</summary>
    public bool PerfLog { get; set; }

    /// <summary>
    /// Android: the saves and settings go into Android's backup (Google's cloud, a new phone), so
    /// they come back when the app is installed again. Read by the app's backup agent (Java,
    /// OpenShiina.Android/Java/BackupAgent.java) under this name.
    /// </summary>
    public bool AndroidBackup { get; set; } = true;

    private static string SettingsFile => Path.Combine(PlayerFolders.Root, "settings.json");
    private static readonly JsonSerializerOptions s_json = new() { WriteIndented = true };

    /// <summary>The saved settings, or the defaults when there are none (or they cannot be read).</summary>
    public static PlayerSettings Load()
    {
        try
        {
            if (File.Exists(SettingsFile) && JsonSerializer.Deserialize<PlayerSettings>(File.ReadAllText(SettingsFile), s_json) is { } settings)
                return settings;
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or JsonException)
        {
            // The defaults
        }
        return new PlayerSettings();
    }

    public void Save()
    {
        Directory.CreateDirectory(PlayerFolders.Root);
        File.WriteAllText(SettingsFile, JsonSerializer.Serialize(this, s_json));
    }

    /// <summary>The sizes of a translation's letters to choose from, in percent.</summary>
    public static readonly int[] TranslationTextSteps = [100, 110, 120, 130, 140];

    /// <summary>A size made one of TranslationTextSteps (the nearest).</summary>
    public static int SnapTextSize(int percent) =>
        TranslationTextSteps.MinBy(s => Math.Abs(s - percent));

    /// <summary>The size of a translation's letters for a game: its own, else the default.</summary>
    public int TextSizeFor(string game) =>
        SnapTextSize(TranslationTextSizes.TryGetValue(game, out int own) ? own : TranslationTextSize);

    /// <summary>
    /// The size one step up (+1) or down (-1) from the game's own (or the default), kept as the
    /// game's; 0 goes back to the default (the game's own taken away). The size now.
    /// </summary>
    public int StepTextSize(string game, int step)
    {
        if (step == 0)
        {
            TranslationTextSizes.Remove(game);
            return TextSizeFor(game);
        }
        int at = Array.IndexOf(TranslationTextSteps, TextSizeFor(game));
        int next = TranslationTextSteps[Math.Clamp(at + Math.Sign(step), 0, TranslationTextSteps.Length - 1)];
        TranslationTextSizes[game] = next;
        return next;
    }

    /// <summary>
    /// ScnVm.Joypad for a game: the setting, or OPENSHIINA_JOYPAD (0 off, 1 on, ini: RIO.INI's
    /// Joypad= as the engine reads it, null here).
    /// </summary>
    public bool? JoypadForGame() => Environment.GetEnvironmentVariable("OPENSHIINA_JOYPAD") switch
    {
        "0" => false,
        "ini" => null,
        { Length: > 0 } => true,
        _ => GameController,
    };

    /// <summary>
    /// The players that have the GPU mode: Windows and Linux. Not phones yet (its choices were measured
    /// on PCs), nor Macs, whose engine library is built without it (native/CMakeLists.txt).
    /// </summary>
    public static bool HasGpuMode => !OperatingSystem.IsAndroid() && !OperatingSystem.IsMacOS();

    /// <summary>The GPU mode for a game: the setting, or OPENSHIINA_GPU (0 off, anything else on).</summary>
    public bool GpuForGame() => Environment.GetEnvironmentVariable("OPENSHIINA_GPU") switch
    {
        "0" => false,
        { Length: > 0 } => true,
        _ => GpuMode && HasGpuMode,
    };

    /// <summary>The frame rate meter: in the title, and perf.log; OPENSHIINA_PERF=0 none, =log both, else the title.</summary>
    public (bool Title, bool Log) PerfForGame() => Environment.GetEnvironmentVariable("OPENSHIINA_PERF") switch
    {
        "0" => (false, false),
        "log" => (true, true),
        { Length: > 0 } => (true, false),
        _ => (ShowFrameRate, PerfLog),
    };

    /// <summary>The on / off settings as the settings page shows them, in the screens' language: on its page (SettingsPages), in their groups.</summary>
    public static IReadOnlyList<SettingSwitch> Switches =>
    [
        new(SettingsPages.Graphics, Strings.GroupOnScreen, Strings.ShowFrameRate, Strings.ShowFrameRateHelp,
            s => s.ShowFrameRate, (s, on) => s.ShowFrameRate = on),
        .. (HasGpuMode
            ? [new SettingSwitch(SettingsPages.Graphics, Strings.GroupGpu, Strings.GpuMode, Strings.GpuModeHelp,
                s => s.GpuMode, (s, on) => s.GpuMode = on)]
            : Array.Empty<SettingSwitch>()),
        new(SettingsPages.Game, Strings.GroupControls, Strings.GameController, Strings.GameControllerHelp,
            s => s.GameController, (s, on) => s.GameController = on),
        new(SettingsPages.Game, Strings.GroupInBackground,
            OperatingSystem.IsAndroid() ? Strings.PauseInBackground : Strings.PauseBehindWindows,
            OperatingSystem.IsAndroid() ? Strings.PauseInBackgroundHelp : Strings.PauseBehindWindowsHelp,
            s => s.PauseInBackground, (s, on) => s.PauseInBackground = on),
        new(SettingsPages.Game, Strings.GroupOnline, Strings.CheckGitHub, Strings.CheckGitHubHelp,
            s => s.CheckGitHub, (s, on) => s.CheckGitHub = on),
        .. (OperatingSystem.IsAndroid()
            ? [new SettingSwitch(SettingsPages.Storage, Strings.GroupSaves, Strings.BackUpSaves, Strings.BackUpSavesHelp,
                s => s.AndroidBackup, (s, on) => s.AndroidBackup = on)]
            : Array.Empty<SettingSwitch>()),
        new(SettingsPages.Debug, Strings.GroupLogs, Strings.WritePerfLog, Strings.WritePerfLogHelp,
            s => s.PerfLog, (s, on) => s.PerfLog = on),
    ];
}

/// <summary>The pages of the settings, in their order.</summary>
public enum SettingsPages
{
    Appearance,
    Graphics,
    Game,
    Storage,
    Debug,
}

/// <summary>An on / off setting: its page and group on the settings page, its name, a line about it, and its value.</summary>
public sealed record SettingSwitch(SettingsPages Page, string Group, string Label, string Help, Func<PlayerSettings, bool> Get, Action<PlayerSettings, bool> Set);
