using System.Runtime.InteropServices;
using System.Text;
using OpenShiina.Scripting;

namespace OpenShiina.Native;

/// <summary>
/// What the C++ engine asks of the player. Every method has a default: nothing happens, a message
/// box answers yes / OK.
/// </summary>
public interface INativeEngineHost
{
    /// <summary>A line for the player's log.</summary>
    void Log(string line) { }

    /// <summary>SetWindowText.</summary>
    void SetTitle(string title) { }

    void SetFullScreen(bool fullScreen) { }

    /// <summary>MessageBoxA, on the engine's thread inside <see cref="NativeEngine.Frame"/>: the button as
    /// Windows numbers it (1 OK, 2 cancel, 6 yes, 7 no).</summary>
    int MessageBox(string text, string caption, int type) => (type & 0xF) is 3 or 4 ? 6 : 1;

    /// <summary>SetCursorPos: the scripts move the mouse to a point of the game's picture.</summary>
    void SetMouse(int x, int y) { }

    /// <summary>SetCursor: the mouse pointer shown over the game, or hidden.</summary>
    void ShowPointer(bool shown) { }

    /// <summary>
    /// The fonts the game's text is drawn with (the player's, as the C# interpreter's): null leaves
    /// it to the library (GDI on Windows, no text elsewhere). Called on the engine's thread.
    /// </summary>
    IScnFonts? Fonts => null;
}

/// <summary>What <see cref="NativeEngine.Frame"/> gives.</summary>
public enum NativeFrame
{
    Error = -1,
    Ended = 0,
    Running = 1,
}

/// <summary>A game that could not start in the C++ engine; the message says why.</summary>
public sealed class NativeEngineException(string message) : Exception(message);

/// <summary>
/// A game on the C++ engine (native/include/openshiina.h): one thread calls it (the game's), except
/// <see cref="Mix"/> (the sound thread's).
/// </summary>
public sealed unsafe class NativeEngine : IDisposable
{
    private readonly EngineHandle m_handle;

    private NativeEngine(EngineHandle handle) => m_handle = handle;

    /// <summary>The library's own version (OS_VERSION), or null when the library cannot be loaded.</summary>
    public static int? LibraryVersion()
    {
        try
        {
            return EngineApi.OsVersion();
        }
        catch (Exception e) when (e is DllNotFoundException or EntryPointNotFoundException or BadImageFormatException)
        {
            return null;
        }
    }

    /// <summary>
    /// Starts a game: <paramref name="dataFolder"/> holds Formats.Json and ScnOps, the save data goes to
    /// <paramref name="savesRoot"/>/&lt;the game's name&gt;. Throws <see cref="NativeEngineException"/>
    /// when it cannot start.
    /// </summary>
    public static NativeEngine Create(string dataFolder, string gameFolder, string savesRoot, INativeEngineHost? host = null)
    {
        var user = GCHandle.Alloc(host ?? new DefaultHost());
        var callbacks = new EngineApi.Callbacks
        {
            Size = sizeof(EngineApi.Callbacks),
            User = GCHandle.ToIntPtr(user),
            Log = &OnLog,
            SetTitle = &OnSetTitle,
            SetFullScreen = &OnSetFullScreen,
            MessageBox = &OnMessageBox,
            SetMouse = &OnSetMouse,
            ShowPointer = &OnShowPointer,
        };
        if (host?.Fonts != null)
        {
            callbacks.FontCreate = &OnFontCreate;
            callbacks.FontDelete = &OnFontDelete;
            callbacks.FontExtent = &OnFontExtent;
            callbacks.FontAscent = &OnFontAscent;
            callbacks.FontGlyph = &OnFontGlyph;
            callbacks.FontAddMemory = &OnFontAddMemory;
            callbacks.FontGaiji = &OnFontGaiji;
            callbacks.FontFaces = &OnFontFaces;
        }
        byte* error = stackalloc byte[1024];
        error[0] = 0;
        nint engine;
        try
        {
            engine = EngineApi.Create(EngineApi.Version, &callbacks, dataFolder, gameFolder, savesRoot, error, 1024);
        }
        catch
        {
            user.Free();
            throw;
        }
        if (engine == 0)
        {
            user.Free();
            throw new NativeEngineException(Marshal.PtrToStringUTF8((nint)error) ?? "The game could not start.");
        }
        return new NativeEngine(new EngineHandle(engine, user));
    }

    /// <summary>One frame, the scripts reading <paramref name="milliseconds"/> as their clock.</summary>
    public NativeFrame Frame(uint milliseconds) => (NativeFrame)EngineApi.Frame(m_handle, milliseconds);

    /// <summary>A window message as Windows numbers it; for WM_CLOSE, false when the scripts keep the
    /// game open.</summary>
    public bool Message(int message, nint wParam, nint lParam) => EngineApi.Message(m_handle, (uint)message, wParam, lParam) != 0;

    /// <summary>
    /// The game's picture, 24-bit BGR rows top first, valid until the next <see cref="Frame"/> or
    /// <see cref="Message"/>; <paramref name="changed"/> is the part changed since the last call
    /// (left, top, right, bottom; empty when right &lt;= left).
    /// </summary>
    public ReadOnlySpan<byte> Picture(out int width, out int height, out int stride, out (int Left, int Top, int Right, int Bottom) changed)
    {
        byte* pixels = EngineApi.Picture(m_handle, out width, out height, out stride, out var area);
        changed = (area.Left, area.Top, area.Right, area.Bottom);
        return pixels == null ? default : new ReadOnlySpan<byte>(pixels, stride * height);
    }

    /// <summary>The next stereo frames of the game's sounds (44,100 Hz, left and right interleaved).</summary>
    public void Mix(Span<float> samples)
    {
        fixed (float* p = samples)
            EngineApi.Mix(m_handle, p, samples.Length / 2);
    }

    /// <summary>A setting (openshiina.h's os_set); false when it is not known or comes too late.</summary>
    public bool Set(string setting, string value) => EngineApi.Set(m_handle, setting, value) != 0;

    /// <summary>"error", "game" or "engine"; null for a name the library does not know.</summary>
    public string? Report(string what)
    {
        int length = EngineApi.Report(m_handle, what, null, 0);
        if (length < 0)
            return null;
        var buffer = new byte[length + 1];
        fixed (byte* p = buffer)
            EngineApi.Report(m_handle, what, p, buffer.Length);
        return Encoding.UTF8.GetString(buffer, 0, length);
    }

    /// <summary>The engine stopped (and the library's threads with the last one).</summary>
    public void Dispose() => m_handle.Dispose();

    private sealed class DefaultHost : INativeEngineHost;

    private static INativeEngineHost HostOf(nint user) => (INativeEngineHost)GCHandle.FromIntPtr(user).Target!;

    private static string Text(byte* text) => Marshal.PtrToStringUTF8((nint)text) ?? "";

    // (an exception must not leave a callback into the C++ engine: written to the log instead)
    private static void Guard(nint user, Action<INativeEngineHost> call)
    {
        try
        {
            call(HostOf(user));
        }
        catch (Exception e)
        {
            try
            {
                HostOf(user).Log($"[player callback] {e.GetType().Name}: {e.Message}");
            }
            catch
            {
                // nothing more to do
            }
        }
    }

    [UnmanagedCallersOnly]
    private static void OnLog(nint user, byte* line)
    {
        string text = Text(line);
        Guard(user, h => h.Log(text));
    }

    [UnmanagedCallersOnly]
    private static void OnSetTitle(nint user, byte* title)
    {
        string text = Text(title);
        Guard(user, h => h.SetTitle(text));
    }

    [UnmanagedCallersOnly]
    private static void OnSetFullScreen(nint user, int fullScreen) => Guard(user, h => h.SetFullScreen(fullScreen != 0));

    [UnmanagedCallersOnly]
    private static int OnMessageBox(nint user, byte* text, byte* caption, int type)
    {
        string message = Text(text), title = Text(caption);
        int answer = (type & 0xF) is 3 or 4 ? 6 : 1;
        Guard(user, h => answer = h.MessageBox(message, title, type));
        return answer;
    }

    [UnmanagedCallersOnly]
    private static void OnSetMouse(nint user, int x, int y) => Guard(user, h => h.SetMouse(x, y));

    [UnmanagedCallersOnly]
    private static void OnShowPointer(nint user, int shown) => Guard(user, h => h.ShowPointer(shown != 0));

    // ---- The player's fonts (os_callbacks.font_*), on the engine's thread ----

    private static IScnFonts FontsOf(nint user) => HostOf(user).Fonts!;

    [UnmanagedCallersOnly]
    private static int OnFontCreate(nint user, EngineApi.FontRequest* r)
    {
        var request = new ScnFontRequest(r->Height, r->Width, r->Escapement, r->Orientation, r->Weight, r->Italic, r->Underline, r->StrikeOut, r->CharSet,
                                         r->Quality, r->PitchAndFamily, Text(r->Face));
        int font = 0;
        Guard(user, _ => font = FontsOf(user).CreateFont(request));
        return font;
    }

    [UnmanagedCallersOnly]
    private static void OnFontDelete(nint user, int font) => Guard(user, _ => FontsOf(user).DeleteFont(font));

    [UnmanagedCallersOnly]
    private static void OnFontExtent(nint user, int font, byte* text, int length, int* width, int* height)
    {
        var bytes = new ReadOnlySpan<byte>(text, Math.Max(length, 0)).ToArray();
        (int W, int H) size = (0, 0);
        Guard(user, _ => size = FontsOf(user).TextExtent(font, bytes));
        *width = size.W;
        *height = size.H;
    }

    [UnmanagedCallersOnly]
    private static int OnFontAscent(nint user, int font)
    {
        int ascent = 0;
        Guard(user, _ => ascent = FontsOf(user).Ascent(font));
        return ascent;
    }

    // The last glyph made: the engine asks again, with room, when its bits did not fit
    [ThreadStatic]
    private static (nint User, int Font, int Code, ScnGlyph Glyph)? t_lastGlyph;

    [UnmanagedCallersOnly]
    private static int OnFontGlyph(nint user, int font, int code, EngineApi.Glyph* metrics, byte* bits, int size)
    {
        ScnGlyph? glyph = t_lastGlyph is { } last && last.User == user && last.Font == font && last.Code == code ? last.Glyph : null;
        if (glyph == null)
        {
            Guard(user, _ => glyph = FontsOf(user).Glyph(font, code));
            glyph ??= ScnGlyph.Blank(0);
            t_lastGlyph = (user, font, code, glyph);
        }
        *metrics = new EngineApi.Glyph
        {
            BlackBoxX = glyph.BlackBoxX, BlackBoxY = glyph.BlackBoxY, OriginX = glyph.OriginX, OriginY = glyph.OriginY,
            CellIncX = glyph.CellIncX, CellIncY = glyph.CellIncY, Pitch = glyph.Pitch,
        };
        if (glyph.Bits.Length <= size)
        {
            glyph.Bits.CopyTo(new Span<byte>(bits, size));
            t_lastGlyph = null;
        }
        return glyph.Bits.Length;
    }

    [UnmanagedCallersOnly]
    private static int OnFontAddMemory(nint user, byte* data, int size)
    {
        var file = new ReadOnlySpan<byte>(data, Math.Max(size, 0)).ToArray();
        int added = 0;
        Guard(user, _ => added = FontsOf(user).AddMemoryFonts(file));
        return added;
    }

    [UnmanagedCallersOnly]
    private static void OnFontGaiji(nint user, int count, int* codes, byte** texts)
    {
        var map = new Dictionary<int, string>(Math.Max(count, 0));
        for (int i = 0; i < count; i++)
            map[codes[i]] = Text(texts[i]);
        Guard(user, _ => FontsOf(user).Gaiji = map);
    }

    // The last face list queried: the engine asks for the count, then again with a buffer
    [ThreadStatic]
    private static (nint User, IReadOnlyList<byte[]> Faces)? t_lastFaces;

    [UnmanagedCallersOnly]
    private static int OnFontFaces(nint user, byte* buffer, int maxCount)
    {
        IReadOnlyList<byte[]>? faces = t_lastFaces is { } last && last.User == user && buffer != null ? last.Faces : null;
        if (faces == null)
        {
            Guard(user, _ => faces = FontsOf(user).FixedPitchJapaneseFaces());
            faces ??= [];
            if (buffer == null && faces.Count > 0)
                t_lastFaces = (user, faces);
        }
        if (buffer != null && maxCount > 0)
        {
            int count = Math.Min(faces.Count, maxCount);
            var span = new Span<byte>(buffer, count * 32);
            span.Clear();
            for (int k = 0; k < count; k++)
            {
                var name = faces[k];
                int len = Math.Min(name.Length, 31);
                name.AsSpan(0, len).CopyTo(span.Slice(k * 32, len));
            }
            t_lastFaces = null;
        }
        return faces.Count;
    }
}

/// <summary>The engine's handle: os_destroy when released, then the player's host let go.</summary>
internal sealed class EngineHandle : SafeHandle
{
    private GCHandle m_host;

    public EngineHandle(nint engine, GCHandle host) : base(0, true)
    {
        SetHandle(engine);
        m_host = host;
    }

    public override bool IsInvalid => handle == 0;

    protected override bool ReleaseHandle()
    {
        EngineApi.Destroy(handle);
        if (m_host.IsAllocated)
            m_host.Free();
        return true;
    }
}
