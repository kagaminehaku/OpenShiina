// A game running on a thread of its own, as the players drive it: the C++ engine (the players'
// NativeGameThread, through native/include/openshiina.h).

namespace OpenShiina.Game;

/// <summary>What a step scheduled on the game's thread may do (IGameRunner.Schedule).</summary>
public interface IGameControl
{
    /// <summary>A window message for the scripts (ScnMessage: keys, mouse buttons, the wheel).</summary>
    void WindowMessage(int message, int wParam, int lParam);

    /// <summary>The translation's files changed (OpenShiina Tools saved them): the scenarios read from now on have the new text.</summary>
    void ReloadTranslation();

    /// <summary>The player's fonts draw differently now (the size of a translation's letters): the glyphs are made again from the next character.</summary>
    void FontsChanged();
}

public interface IGameRunner : IDisposable
{
    /// <summary>The engine keeps the game's pace: the window draws on <see cref="FrameReady"/>, no <see cref="FrameTick"/> needed.</summary>
    bool PacesItself { get; }

    /// <summary>A new picture to take (on the window's thread), at the game's pace.</summary>
    event Action? FrameReady;

    /// <summary>The title the frame rate meter asks for (on the window's thread).</summary>
    event Action<string>? TitleChanged;

    /// <summary>The game stopped (on the window's thread): the scripts ended it (error null), or an error and the crash log's path.</summary>
    event Action<Exception?, string?>? Stopped;

    /// <summary>The answer to <see cref="RequestClose"/> (on the window's thread): true when the window may close.</summary>
    event Action<bool>? CloseAnswered;

    /// <summary>The engine still runs frames.</summary>
    bool Running { get; }

    /// <summary>Starts the game; events are raised on the calling thread's SynchronizationContext.</summary>
    void Start();

    /// <summary>The window drew a frame: the engine may run the next one.</summary>
    void FrameTick();

    /// <summary>A window event for the scripts (focus, Alt+Enter).</summary>
    void Post(ScnEvent e);

    /// <summary>A window message for the scripts (ScnMessage: keys, mouse buttons, the wheel).</summary>
    void PostMessage(int message, int wParam, int lParam);

    /// <summary>Steps run on the game's thread before frames to come: frame 0 is the next one.</summary>
    void Schedule(params (int Frame, Action<IGameControl> Do)[] steps);

    /// <summary>
    /// The message lines shown ("MAK00.TXT:28"), each time it changes, to <paramref name="shown"/>
    /// on the engine's thread; they are looked for only from then on.
    /// </summary>
    void WatchLines(Action<string> shown);

    /// <summary>The player closes the window: the scripts run what they do on closing (WM_CLOSE) and answer.</summary>
    void RequestClose();

    /// <summary>
    /// When there is a new picture, copies into <paramref name="target"/> (which keeps the last one
    /// taken, BGRA) the part that changed since then: <paramref name="area"/>, maybe empty.
    /// </summary>
    bool TakeFrame(Span<byte> target, int stride, out ScreenArea area);
}
