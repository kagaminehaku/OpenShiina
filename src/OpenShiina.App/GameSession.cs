// A game running: the C++ engine on a thread of its own (NativeGameThread), so slow frames never
// hold up the window (its input, moving, resizing); each frame the window shows lets it run one frame, and the
// window takes the latest picture as BGRA. Calls the scripts make to the window (title, full
// screen, message boxes, moving the pointer) cross to the window's thread.

using System.Diagnostics;
using Avalonia.Threading;
using NAudio.Wave;
using OpenShiina.Archives;
using OpenShiina.Game;
using OpenShiina.Native;
using OpenShiina.Scripting;

namespace OpenShiina.App;

/// <summary>What the game needs from the window it runs in; called on the window's thread.</summary>
public interface IGameWindow
{
    void SetTitle(string title);

    /// <summary>The frame rate meter's line (the setting "Show the frame rate"), once a second.</summary>
    void ShowFrameRate(string text);

    void SetFullScreen(bool fullScreen);
    Task<int> ShowMessageAsync(string text, string caption, int type);

    /// <summary>Moves the system's pointer to (x, y) of the game's picture, where it can.</summary>
    void MovePointer(int x, int y);
    void ShowPointer(bool shown);

    /// <summary>The game stopped: the scripts ended it (error null), or an error with the crash log's path.</summary>
    void Stopped(Exception? error, string? log);
}

public sealed class GameSession : IDisposable
{
    public GameData Data { get; }
    public GameSetup Setup { get; }
    public InputState Input { get; } = new();
    public int Width => Setup.Width;
    public int Height => Setup.Height;

    private readonly IGameWindow m_window;
    private readonly NativeSession m_host;
    private readonly NativeGameThread m_thread;

    /// <summary>
    /// Starts the game on the C++ engine; <paramref name="playFrom"/> (OpenShiina Tools' Play from
    /// here): a new game starts at that line of a scenario, one of the game's scenarios.
    /// </summary>
    public GameSession(GameData data, IGameWindow window, (string File, int Line, IReadOnlyCollection<string> Scenarios)? playFrom = null)
    {
        Data = data;
        m_window = window;
        Setup = GameSetup.Read(data);
        m_host = NativeSession.Start(this, playFrom);
        TranslationTextSize = Setup.Settings.TextSizeFor(Data.SchemeName);
        m_thread = m_host.Thread;
        m_thread.TitleChanged += title => m_window.ShowFrameRate(title);
        m_thread.Stopped += (error, log) => m_window.Stopped(error, log);
        m_thread.CloseAnswered += close => CloseAnswered?.Invoke(close);
    }

    /// <summary>The scripts' answer to <see cref="RequestClose"/> (on the window's thread): true when the window may close.</summary>
    public event Action<bool>? CloseAnswered;

    /// <summary>The interpreter keeps the game's pace: draw on <see cref="FrameReady"/>, no <see cref="FrameTick"/> needed.</summary>
    public bool PacesItself => m_thread.PacesItself;

    /// <summary>A new picture to take (on the window's thread), at the game's pace.</summary>
    public event Action? FrameReady
    {
        add => m_thread.FrameReady += value;
        remove => m_thread.FrameReady -= value;
    }

    /// <summary>The interpreter still runs frames.</summary>
    public bool Running => m_thread.Running;

    /// <summary>The player closes the window: the scripts run what they do on closing (WM_CLOSE) and answer.</summary>
    public void RequestClose() => m_thread.RequestClose();

    /// <summary>Starts the interpreter; call it on the window's thread.</summary>
    public void Start() => m_thread.Start();

    /// <summary>The window drew a frame: the interpreter may run the next one.</summary>
    public void FrameTick() => m_thread.FrameTick();

    /// <summary>Window events for the scripts (focus, Alt+Enter, closing).</summary>
    public void Post(ScnEvent e) => m_thread.Post(e);

    /// <summary>A window message for the scripts (ScnMessage: keys, mouse buttons, the wheel).</summary>
    public void PostMessage(int message, int wParam, int lParam) => m_thread.PostMessage(message, wParam, lParam);

    /// <summary>Steps run on the game's thread before frames to come: frame 0 is the next one.</summary>
    public void Schedule(params (int Frame, Action<IGameControl> Do)[] steps) => m_thread.Schedule(steps);

    /// <summary>The size of a translation's letters now, in percent (PlayerSettings.TranslationTextSteps).</summary>
    public int TranslationTextSize { get; private set; }

    /// <summary>
    /// The size of a translation's letters changed while the game plays (Aa, Alt + / -): on the
    /// engine's thread before its next frame, the letters drawn from then on in the new size.
    /// </summary>
    public void SetTranslationTextSize(int percent)
    {
        percent = PlayerSettings.SnapTextSize(percent);
        if (percent == TranslationTextSize)
            return;
        TranslationTextSize = percent;
        var fonts = m_host.TextFonts;
        m_thread.Schedule((0, control =>
        {
            fonts.TranslationScale = percent / 100f;
            control.FontsChanged();
        }));
    }

    /// <summary>
    /// The message lines shown ("MAK00.TXT:28"), each time it changes, to <paramref name="shown"/>
    /// on the engine's thread (they are looked for only from now on).
    /// </summary>
    public void WatchLines(Action<string> shown) => m_thread.WatchLines(shown);

    /// <summary>
    /// When there is a new picture, copies into <paramref name="target"/> (which keeps the last
    /// one taken) the part that changed: <paramref name="area"/>, maybe empty.
    /// </summary>
    public bool TakeFrame(Span<byte> target, int stride, out ScreenArea area) => m_thread.TakeFrame(target, stride, out area);

    private bool m_disposed;

    public void Dispose()
    {
        if (m_disposed)
            return;
        m_disposed = true;
        m_thread.Dispose();
        m_host.Dispose();
        Data.Dispose();
    }

    /// <summary>
    /// The game on the C++ engine: the engine (its files, saves, text, movies and mixer are its
    /// own), the window's side of its callbacks, and the player's sound output pulling its mix.
    /// </summary>
    private sealed class NativeSession : IDisposable, INativeEngineHost
    {
        private readonly GameSession m_session;
        private NativeEngine? m_engine;
        private IDisposable? m_output;
        // The game's text in the player's fonts
        private readonly SkiaFonts m_fonts = new();

        public IScnFonts? Fonts => m_fonts;

        /// <summary>The game's text in the player's fonts (SkiaFonts.TranslationScale is set on the engine's thread).</summary>
        public SkiaFonts TextFonts => m_fonts;

        public NativeGameThread Thread { get; private set; } = null!;

        private NativeSession(GameSession session) => m_session = session;

        /// <summary>The game started on the C++ engine (an error when the engine refused it).</summary>
        public static NativeSession Start(GameSession session, (string File, int Line, IReadOnlyCollection<string> Scenarios)? playFrom)
        {
            if (NativeEngine.LibraryVersion() == null)
                throw new NativeEngineException("The C++ engine's library is not there for this platform.");
            var native = new NativeSession(session);
            try
            {
                var engine = NativeEngine.Create(EngineData(), session.Data.Folder, Path.Combine(PlayerFolders.Root, "scn"), native);
                native.m_engine = engine;
                // A Chinese translation's Big5 or GBK, as the engine tells it from the scenarios:
                // the characters it gives the fonts are in it
                if (int.TryParse(engine.Report("code_page"), out int codePage) && codePage != 932)
                    native.m_fonts.CodePage = codePage;
                // The translation chosen for the game (GameData.TranslationFolder): null its own, "" none
                engine.Set("translation", session.Data.TranslationFolder switch { null => "", "" => "none", var folder => folder });
                // The settings (Settings > Storage, Graphics, Game, Debug) as the engine takes them
                var settings = session.Setup.Settings;
                engine.Set("file_cache", FileCachePresets.Bytes(settings.FileCache).ToString(System.Globalization.CultureInfo.InvariantCulture));
                engine.Set("pause_in_background", settings.PauseInBackground ? "1" : "0");
                engine.Set("joypad", session.Setup.Joypad switch { null => "ini", true => "1", false => "0" });
                // (the GPU it takes, or why none, goes into engine.log)
                if (settings.GpuForGame())
                    engine.Set("gpu", "1");
                if (playFrom is { } from)
                    engine.Set("play_from", string.Join('\n', from.Scenarios.Prepend($"{from.File}:{from.Line}")));
                // The reader's size for a translation's letters, this game's own or the default (Aa, Alt + / -)
                native.m_fonts.TranslationScale = settings.TextSizeFor(session.Data.SchemeName) / 100f;
                native.Thread = new NativeGameThread(engine, session.Input, session.Setup, session.Data.SchemeName);
                native.m_output = PlayerPlatform.StartSound(new Mix(engine));
                return native;
            }
            catch
            {
                native.Dispose();
                throw;
            }
        }

        /// <summary>
        /// The folder of the engine's data: Formats.Json as the player has it and the opcode tables
        /// (ScnOps, kept in the player's program), written where the player keeps its data.
        /// </summary>
        private static string EngineData()
        {
            string folder = Path.Combine(PlayerFolders.Root, "engine");
            EngineTables.Write(Path.Combine(folder, "ScnOps"));
            string formats = FormatManager.Instance.SchemeFilePath ?? throw new IOException("Formats.Json was not found.");
            string copy = Path.Combine(folder, FormatManager.SchemeFileName);
            var from = new FileInfo(formats);
            var to = new FileInfo(copy);
            if (!to.Exists || to.Length != from.Length || to.LastWriteTimeUtc != from.LastWriteTimeUtc)
            {
                File.Copy(formats, copy, true);
                File.SetLastWriteTimeUtc(copy, from.LastWriteTimeUtc);
            }
            return folder;
        }

        public void SetTitle(string title) => Dispatcher.UIThread.Post(() => m_session.m_window.SetTitle(title));

        public void SetFullScreen(bool fullScreen) => Dispatcher.UIThread.Post(() => m_session.m_window.SetFullScreen(fullScreen));

        /// <summary>The scripts wait for the answer, as MessageBoxA waits; the window stays live.</summary>
        public int MessageBox(string text, string caption, int type) =>
            Dispatcher.UIThread.InvokeAsync(() => m_session.m_window.ShowMessageAsync(text, caption, type)).GetAwaiter().GetResult();

        public void SetMouse(int x, int y)
        {
            m_session.Input.Position = (x, y);
            Dispatcher.UIThread.Post(() => m_session.m_window.MovePointer(x, y));
        }

        public void ShowPointer(bool shown) => Dispatcher.UIThread.Post(() => m_session.m_window.ShowPointer(shown));

        /// <summary>The engine's log lines (script errors passed over, message boxes, a callback's error): engine.log in the save folder.</summary>
        public void Log(string line)
        {
            Debug.WriteLine(line);
            try
            {
                File.AppendAllText(Path.Combine(m_session.Setup.SaveFolder, "engine.log"), $"{DateTime.Now:yyyy-MM-dd HH:mm:ss} {line}{Environment.NewLine}");
            }
            catch (IOException)
            {
                // Only for finding problems
            }
        }

        public void Dispose()
        {
            // The sound output stops pulling before the engine goes
            m_output?.Dispose();
            m_output = null;
            Thread?.Dispose();
            // (a thread still held by a message box the scripts wait for keeps the engine: it is
            // left as it is, as the C# interpreter is left to its finalizer)
            if (Thread == null || Thread.Ended)
            {
                m_engine?.Dispose();
                m_engine = null;
                m_fonts.Dispose();
            }
        }

        /// <summary>The engine's mixer as the player's sound output takes it: stereo floats at 44,100 Hz.</summary>
        private sealed class Mix(NativeEngine engine) : ISampleProvider
        {
            public WaveFormat WaveFormat { get; } = WaveFormat.CreateIeeeFloatWaveFormat(44100, 2);

            public int Read(float[] buffer, int offset, int count)
            {
                engine.Mix(buffer.AsSpan(offset, count & ~1));
                return count;
            }
        }
    }
}
