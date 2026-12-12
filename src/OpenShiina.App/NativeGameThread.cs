// A game on the C++ engine (OpenShiina.Native over native/include/openshiina.h): the engine on a
// thread of its own at the game's pace (up to 60 frames a second) or the screen's, so slow frames
// never hold up the window (its input, moving, resizing); window events and messages queued for
// that thread, steps scheduled before frames to come; the part of the picture that changed copied
// as BGRA into a buffer the window takes. The engine keeps the keys and buttons held from the
// window messages; the mouse's place is sent as WM_MOUSEMOVE before a frame when it moved. The
// engine's sound is pulled by the player's output from its mixer (os_mix); movies, text and the
// game's files are the engine's own.

using System.Collections.Concurrent;
using System.Diagnostics;
using OpenShiina.Game;
using OpenShiina.Native;
using OpenShiina.Scripting;

namespace OpenShiina.App;

public sealed class NativeGameThread : IGameRunner, IGameControl
{
    private const int MouseMove = 0x0200;

    private readonly NativeEngine m_engine;
    private readonly InputState m_input;
    private readonly string m_saveFolder;
    private readonly string m_name;
    private readonly bool m_showFrameRate, m_perfLog;
    private readonly Thread m_thread;
    private readonly SemaphoreSlim m_frameTick = new(0, 1);
    private readonly bool m_gamePace;
    private int m_readyPosted;
    private readonly ConcurrentQueue<Action> m_events = new();
    private readonly List<(int Frame, Action<IGameControl> Do)> m_scheduled = new();
    private SynchronizationContext? m_window;
    private volatile bool m_stop, m_finished, m_closed;
    private int m_frames;
    private readonly Stopwatch m_clock = Stopwatch.StartNew();
    private (int X, int Y) m_mouseSent = (int.MinValue, int.MinValue);
    // The joystick as the engine was told it last (Settings > Game controller: InputState.Joystick)
    private ScnJoystick? m_padSent;
    private bool m_padTold;
    // The message lines shown (WatchLines): who is told, and the last one told
    private Action<string>? m_lines;
    private string? m_lineTold;

    // The latest picture (BGRA) and the buffer it is drawn into
    private readonly object m_frameLock = new();
    private byte[] m_front, m_back;
    private bool m_frameNew;
    private ScreenArea m_backStale, m_untaken;

    public int Width { get; }
    public int Height { get; }

    public NativeGameThread(NativeEngine engine, InputState input, GameSetup setup, string name)
    {
        m_engine = engine;
        m_input = input;
        m_saveFolder = setup.SaveFolder;
        m_name = name;
        (m_showFrameRate, m_perfLog) = setup.Settings.PerfForGame();
        Width = setup.Width;
        Height = setup.Height;
        m_gamePace = setup.Settings.FramePacing == FramePacing.Game;
        m_front = new byte[Width * Height * 4];
        m_back = new byte[Width * Height * 4];
        m_thread = new Thread(Run) { IsBackground = true, Name = "OpenShiina engine (C++)" };
    }

    public bool PacesItself => m_gamePace;
    public event Action? FrameReady;
    public event Action<string>? TitleChanged;
    public event Action<Exception?, string?>? Stopped;
    public event Action<bool>? CloseAnswered;
    public bool Running => !m_finished && !m_stop && !m_closed;

    /// <summary>The translation's files changed (OpenShiina Tools saved them): the scenarios read from now on have the new text.</summary>
    public void ReloadTranslation() => m_engine.Set("reload_translation", "1");

    /// <summary>The player's fonts draw differently now: the engine asks them for its glyphs again (os_set "fonts_changed").</summary>
    public void FontsChanged() => m_engine.Set("fonts_changed", "1");

    public void WatchLines(Action<string> shown) => m_events.Enqueue(() =>
    {
        m_lines += shown;
        m_engine.Set("lines", "1");
    });

    /// <summary>The engine's thread has ended (after <see cref="Dispose"/>): the engine may go.</summary>
    public bool Ended => !m_thread.IsAlive;

    public void Start()
    {
        m_window = SynchronizationContext.Current ?? new SynchronizationContext();
        m_thread.Start();
    }

    public void FrameTick()
    {
        if (m_frameTick.CurrentCount == 0)
        {
            try
            {
                m_frameTick.Release();
            }
            catch (SemaphoreFullException)
            {
                // Released by another tick in between
            }
        }
    }

    public void Post(ScnEvent e) => m_events.Enqueue(() =>
    {
        switch (e)
        {
            case ScnEvent.Activate:
            case ScnEvent.Deactivate:
                m_engine.Message(ScnMessage.ActivateApp, e == ScnEvent.Activate ? 1 : 0, 0);
                break;
            case ScnEvent.ToggleFullScreen:
                // Alt+Enter, as the engine takes it (openshiina.h, os_message)
                m_engine.Message(ScnMessage.SysKeyDown, 0x0D, ScnMessage.Key(0x1C, true, false) | 1 << 29);
                break;
        }
    });

    public void PostMessage(int message, int wParam, int lParam) => m_events.Enqueue(() => WindowMessage(message, wParam, lParam));

    /// <summary>A window message to the engine now (the engine's thread: queued messages and scheduled steps).</summary>
    public void WindowMessage(int message, int wParam, int lParam) => m_engine.Message(message, wParam, lParam);

    public void Schedule(params (int Frame, Action<IGameControl> Do)[] steps) => m_events.Enqueue(() =>
    {
        int now = m_frames;
        foreach (var (frame, step) in steps)
            m_scheduled.Add((now + Math.Max(frame, 0), step));
    });

    private void RunScheduled()
    {
        if (m_scheduled.Count == 0)
            return;
        var due = m_scheduled.Where(s => s.Frame <= m_frames).OrderBy(s => s.Frame).ToList();
        if (due.Count == 0)
            return;
        m_scheduled.RemoveAll(s => s.Frame <= m_frames);
        foreach (var (_, step) in due)
            step(this);
    }

    public void RequestClose() => m_events.Enqueue(() =>
    {
        bool close = m_engine.Message(ScnMessage.Close, 0, 0);
        if (close)
            m_closed = true;
        m_window!.Post(_ => CloseAnswered?.Invoke(close), null);
    });

    public bool TakeFrame(Span<byte> target, int stride, out ScreenArea area)
    {
        lock (m_frameLock)
        {
            area = default;
            if (!m_frameNew)
                return false;
            m_frameNew = false;
            area = m_untaken;
            m_untaken = default;
            int row = Width * 4, from = area.L * 4, bytes = area.Width * 4;
            for (int y = area.T; y < area.B; y++)
                m_front.AsSpan(y * row + from, bytes).CopyTo(target.Slice(y * stride + from, bytes));
            return true;
        }
    }

    [System.Runtime.InteropServices.DllImport("winmm.dll")]
    private static extern uint timeBeginPeriod(uint period);

    [System.Runtime.InteropServices.DllImport("winmm.dll")]
    private static extern uint timeEndPeriod(uint period);

    private void Run()
    {
        bool fineClock = m_gamePace && OperatingSystem.IsWindows() && timeBeginPeriod(1) == 0;
        if (m_perfLog)
            m_engine.Set("perf", "1");
        long next = Stopwatch.GetTimestamp(), interval = Stopwatch.Frequency / 60;
        var rateClock = Stopwatch.StartNew();
        int rateFrames = 0;
        double worst = 0;
        try
        {
            while (!m_stop)
            {
                if (m_gamePace)
                {
                    for (long wait; !m_stop && (wait = (next - Stopwatch.GetTimestamp()) * 1000 / Stopwatch.Frequency) > 0; )
                        m_frameTick.Wait((int)Math.Min(wait, 100));
                }
                else
                    m_frameTick.Wait(1000 / 60);
                if (m_stop)
                    break;
                long started = Stopwatch.GetTimestamp();
                while (!m_closed && m_events.TryDequeue(out var e))
                    e();
                if (!m_closed)
                    RunScheduled();
                if (m_closed)
                    continue;
                // The mouse where the window has it (the engine takes its moves as WM_MOUSEMOVE)
                var mouse = m_input.Position;
                if (mouse != m_mouseSent)
                {
                    m_mouseSent = mouse;
                    m_engine.Message(MouseMove, m_input.Buttons, ScnMessage.Point(mouse.X, mouse.Y));
                }
                var pad = m_input.Joystick;
                if (!m_padTold || pad != m_padSent)
                {
                    m_padTold = true;
                    m_padSent = pad;
                    m_engine.Set("joystick", pad is { } p ? $"{p.X},{p.Y},{p.Buttons}" : "none");
                }
                var result = m_engine.Frame((uint)m_clock.ElapsedMilliseconds);
                m_frames++;
                if (result == NativeFrame.Ended)
                {
                    m_finished = true;
                    m_window!.Post(_ => Stopped?.Invoke(null, null), null);
                    return;
                }
                CopyFrame();
                if (m_lines != null && m_engine.Report("line") is { Length: > 0 } line && line != m_lineTold)
                {
                    m_lineTold = line;
                    m_lines(line);
                }
                if (result == NativeFrame.Error)
                    throw new NativeEngineException(m_engine.Report("error") ?? "The engine stopped.");
                if (m_showFrameRate || m_perfLog)
                {
                    double ms = (Stopwatch.GetTimestamp() - started) * 1000.0 / Stopwatch.Frequency;
                    if (ms > worst)
                        worst = ms;
                    rateFrames++;
                    if (rateClock.ElapsedMilliseconds >= 1000)
                    {
                        double fps = rateFrames * 1000.0 / rateClock.ElapsedMilliseconds;
                        string title = $"{m_name} - {fps:F0} fps, slowest {worst:F1} ms";
                        if (m_perfLog)
                            WritePerf(title);
                        rateClock.Restart();
                        rateFrames = 0;
                        worst = 0;
                        if (m_showFrameRate)
                            m_window!.Post(_ => TitleChanged?.Invoke(title), null);
                    }
                }
                if (m_gamePace)
                    next = started - next > interval ? started + interval : next + interval;
            }
        }
        catch (Exception ex)
        {
            m_finished = true;
            if (m_stop)
                return;
            string? log = Path.Combine(m_saveFolder, "crash.log");
            try
            {
                File.AppendAllText(log, $"{DateTime.Now:yyyy-MM-dd HH:mm:ss} (C++ engine {m_engine.Report("engine")}, {m_engine.Report("game")}): {ex.Message}{Environment.NewLine}");
            }
            catch (IOException)
            {
                log = null;
            }
            m_window!.Post(_ => Stopped?.Invoke(ex, log), null);
        }
        finally
        {
            if (fineClock)
                timeEndPeriod(1);
        }
    }

    /// <summary>perf.log in the save folder (Settings > Debug): each second's frame rate and where the engine's time went.</summary>
    private void WritePerf(string rate)
    {
        try
        {
            File.AppendAllText(Path.Combine(m_saveFolder, "perf.log"), $"{DateTime.Now:HH:mm:ss} {rate}{Environment.NewLine}{m_engine.Report("perf")}");
        }
        catch (IOException)
        {
            // Only for finding problems
        }
    }

    /// <summary>The part of the engine's picture that changed, as BGRA, into the back buffer; then the buffers swap.</summary>
    private void CopyFrame()
    {
        var picture = m_engine.Picture(out int width, out int height, out int stride, out var area);
        var changed = new ScreenArea(area.Left, area.Top, area.Right, area.Bottom).Clip(Width, Height);
        if (picture.IsEmpty || changed.IsEmpty)
            return;
        var copy = changed.Union(m_backStale).Clip(Math.Min(width, Width), Math.Min(height, Height));
        for (int y = copy.T; y < copy.B; y++)
            PixelRows.BgrToBgra(picture.Slice(y * stride + copy.L * 3, copy.Width * 3), m_back.AsSpan((y * Width + copy.L) * 4, copy.Width * 4));
        lock (m_frameLock)
        {
            (m_front, m_back) = (m_back, m_front);
            m_backStale = changed;
            m_untaken = m_untaken.Union(changed);
            m_frameNew = true;
        }
        if (m_gamePace && m_window != null && Interlocked.Exchange(ref m_readyPosted, 1) == 0)
            m_window.Post(_ =>
            {
                Volatile.Write(ref m_readyPosted, 0);
                FrameReady?.Invoke();
            }, null);
    }

    /// <summary>Stops the engine's thread (a message box the scripts wait for can hold it: not waited for long).</summary>
    public void Dispose()
    {
        if (m_stop)
            return;
        m_stop = true;
        FrameTick();
        if (m_thread.IsAlive)
            m_thread.Join(1000);
    }
}
