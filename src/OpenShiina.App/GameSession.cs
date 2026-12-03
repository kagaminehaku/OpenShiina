// A game running: the engine on a thread of its own (Core's GameThread for the C# interpreter,
// NativeGameThread for the C++ engine: PlayerSettings.Engine), so slow frames never hold up the
// window (its input, moving, resizing); each frame the window shows lets it run one frame, and the
// window takes the latest picture as BGRA. Calls the scripts make to the window (title, full
// screen, message boxes, moving the pointer) cross to the window's thread.

using System.Diagnostics;
using Avalonia.Threading;
using NAudio.Wave;
using OpenShiina.Archives;
using OpenShiina.Audio;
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
    private readonly IDisposable m_host;
    private readonly IGameRunner m_thread;

    /// <summary>The game runs on the C++ engine (else on the C# interpreter).</summary>
    public bool Native { get; }

    /// <summary>
    /// Starts the game on the engine PlayerSettings.Engine names (OPENSHIINA_ENGINE=cpp / cs
    /// overrides it), the C# interpreter when <paramref name="needsInterpreter"/> (OpenShiina Tools:
    /// Play from here, the line shown) or when the C++ engine cannot run it here.
    /// </summary>
    public GameSession(GameData data, IGameWindow window, bool needsInterpreter = false)
    {
        Data = data;
        m_window = window;
        Setup = GameSetup.Read(data);
        if (!needsInterpreter && WantsNative(Setup.Settings) && NativeSession.TryStart(this) is { } native)
        {
            Native = true;
            m_host = native;
            m_thread = native.Thread;
        }
        else
        {
            var host = new Host(this);
            m_host = host;
            m_thread = new GameThread(Setup.CreateVm(host), Setup, data.SchemeName);
        }
        m_thread.TitleChanged += title => m_window.ShowFrameRate(title);
        m_thread.Stopped += (error, log) => m_window.Stopped(error, log);
        m_thread.CloseAnswered += close => CloseAnswered?.Invoke(close);
    }

    private static bool WantsNative(PlayerSettings settings) =>
        Environment.GetEnvironmentVariable("OPENSHIINA_ENGINE") switch
        {
            "cpp" => true,
            "cs" => false,
            _ => settings.Engine == GameEngine.Native,
        };

    /// <summary>Why the C++ engine did not start the last game it was asked to (null when it did): for the log.</summary>
    public static string? NativeProblem { get; private set; }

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

    /// <summary>Steps run on the game's thread before frames to come (GameThread.Schedule): frame 0 is the next one.</summary>
    public void Schedule(params (int Frame, Action<IGameControl> Do)[] steps) => m_thread.Schedule(steps);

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
        // The game's text in the player's fonts, as the C# interpreter draws it on every platform
        private readonly SkiaFonts m_fonts = new();

        public IScnFonts? Fonts => m_fonts;

        public NativeGameThread Thread { get; private set; } = null!;

        private NativeSession(GameSession session) => m_session = session;

        /// <summary>The game started on the C++ engine, or null (no library for this platform, or the engine refused the game).</summary>
        public static NativeSession? TryStart(GameSession session)
        {
            if (NativeEngine.LibraryVersion() is not { } version)
            {
                NativeProblem = "The C++ engine's library is not there for this platform.";
                return null;
            }
            var native = new NativeSession(session);
            try
            {
                var engine = NativeEngine.Create(EngineData(), session.Data.Folder, Path.Combine(PlayerFolders.Root, "scn"), native);
                native.m_engine = engine;
                // The translation chosen for the game (GameData.TranslationFolder): null its own, "" none
                engine.Set("translation", session.Data.TranslationFolder switch { null => "", "" => "none", var folder => folder });
                native.Thread = new NativeGameThread(engine, session.Input, session.Setup, session.Data.SchemeName);
                native.m_output = PlayerPlatform.StartSound(new Mix(engine));
                NativeProblem = null;
                return native;
            }
            catch (Exception e) when (e is NativeEngineException or DllNotFoundException or EntryPointNotFoundException or BadImageFormatException or IOException
                                          or UnauthorizedAccessException)
            {
                NativeProblem = $"The C++ engine (library version {version}) did not start the game: {e.Message}";
                native.Dispose();
                return null;
            }
        }

        /// <summary>
        /// The folder of the engine's data: Formats.Json as the player has it and the opcode tables
        /// (ScnOps, kept in the player's program), written where the player keeps its data.
        /// </summary>
        private static string EngineData()
        {
            string folder = Path.Combine(PlayerFolders.Root, "engine");
            ScnOpcodes.WriteTables(Path.Combine(folder, "ScnOps"));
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

    /// <summary>The platform for the interpreter: called on the interpreter's thread.</summary>
    private sealed class Host : IScnHost, IDisposable
    {
        private readonly GameSession m_session;
        private readonly Stopwatch m_clock = Stopwatch.StartNew();
        private readonly ScnMixer m_mixer = new();
        private readonly ScnSound m_sound;
        private readonly ScnMusic m_music;
        private readonly IDisposable? m_output;
        private readonly SkiaFonts m_fonts = new();

        public Host(GameSession session)
        {
            m_session = session;
            m_sound = new ScnSound(m_mixer);
            m_music = new ScnMusic(m_mixer);
            m_output = PlayerPlatform.StartSound(m_mixer.Output);
        }

        public byte[]? ReadFile(string name) => m_session.Data.Read(name);
        public long? ArchiveFileSize(string name) => m_session.Data.Size(name);
        public long? ArchiveFileSize(string archive, string name) => m_session.Data.Size(archive, name);
        public IReadOnlyList<string> ArchiveFileNames(string extension) => m_session.Data.Names(extension);
        public bool MountArchive(string archive, bool mounted) => m_session.Data.Mount(archive, mounted);
        public byte[]? ExecutableCopy(string name) => m_session.Data.ExecutableCopy(LooseFileSize(name));

        public byte[]? ReadLooseFile(string name) => m_session.Data.LooseFile(name) is { } path ? File.ReadAllBytes(path) : null;
        public long? LooseFileSize(string name) => m_session.Data.LooseFile(name) is { } path ? new FileInfo(path).Length : null;

        public uint Milliseconds => (uint)m_clock.ElapsedMilliseconds;

        public void SetTitle(string title) => Dispatcher.UIThread.Post(() => m_session.m_window.SetTitle(title));

        public void SetFullScreen(bool fullScreen) => Dispatcher.UIThread.Post(() => m_session.m_window.SetFullScreen(fullScreen));

        public string SaveFolder => m_session.Setup.SaveFolder;

        private string SavePath(string name) => Path.Combine(SaveFolder, Path.GetFileName(name));

        public byte[]? ReadSaveFile(string name) => File.Exists(SavePath(name)) ? File.ReadAllBytes(SavePath(name)) : null;

        public void WriteSaveFile(string name, byte[] data) => File.WriteAllBytes(SavePath(name), data);

        public void DeleteSaveFile(string name) => File.Delete(SavePath(name));

        /// <summary>The scripts wait for the answer, as MessageBoxA waits; the window stays live.</summary>
        public int MessageBox(string text, string caption, int type) =>
            Dispatcher.UIThread.InvokeAsync(() => m_session.m_window.ShowMessageAsync(text, caption, type)).GetAwaiter().GetResult();

        public IScnFonts? Fonts => m_fonts;

        public IScnSound? Sound => m_sound;

        public IScnMusic? Music => m_music;

        public void PauseSound(bool paused) => m_mixer.Paused = paused;

        public bool KeyDown(int virtualKey) => m_session.Input.IsDown(virtualKey);

        public int MouseButtons => m_session.Input.Buttons;

        public bool Active => m_session.Input.Active;

        public (int X, int Y) MousePosition => m_session.Input.Position;

        /// <summary>The scripts see the new position at once, whether or not the platform can move the pointer.</summary>
        public void SetMousePosition(int x, int y)
        {
            m_session.Input.Position = (x, y);
            Dispatcher.UIThread.Post(() => m_session.m_window.MovePointer(x, y));
        }

        public void ShowPointer(bool shown) => Dispatcher.UIThread.Post(() => m_session.m_window.ShowPointer(shown));

        public ScnJoystick? Joystick => m_session.Input.Joystick;

        public void Dispose()
        {
            m_output?.Dispose();
            m_sound.Dispose();
            m_music.Dispose();
            m_mixer.Dispose();
            m_fonts.Dispose();
        }
    }
}
