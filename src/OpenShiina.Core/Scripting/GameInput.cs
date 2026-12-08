// What the players pass to the engine and take from it: window events, window messages as
// Windows numbers them (the C++ engine takes them through os_message), the joystick, and the
// rectangle of the picture that changed.

namespace OpenShiina.Scripting;

/// <summary>Window events the host passes on to the scripts.</summary>
public enum ScnEvent
{
    /// <summary>Alt+Enter.</summary>
    ToggleFullScreen,
    /// <summary>The window lost the focus (WM_ACTIVATEAPP with wParam 0).</summary>
    Deactivate,
    /// <summary>The window got the focus (WM_ACTIVATEAPP with wParam 1).</summary>
    Activate,
}

/// <summary>The window messages the hosts pass on (Windows' numbers).</summary>
public static class ScnMessage
{
    public const int Paint = 0x000F, Close = 0x0010, ActivateApp = 0x001C, KeyDown = 0x0100, KeyUp = 0x0101,
        SysKeyDown = 0x0104, Timer = 0x0113, LButtonDown = 0x0201, LButtonUp = 0x0202, LButtonDoubleClick = 0x0203,
        RButtonDown = 0x0204, RButtonUp = 0x0205, MButtonDown = 0x0207, MButtonUp = 0x0208, MouseWheel = 0x020A;

    /// <summary>lParam of a mouse message: the point in the game's picture.</summary>
    public static int Point(int x, int y) => (y << 16) | (x & 0xFFFF);

    /// <summary>lParam of WM_KEYDOWN / WM_KEYUP: one press, the key's scan code, and the up / repeat bits.</summary>
    public static int Key(int scanCode, bool down, bool repeat) =>
        1 | (scanCode & 0xFF) << 16 | (repeat || !down ? 1 << 30 : 0) | (down ? 0 : 1 << 31);
}

/// <summary>A joystick's position (X and Y from 0 to 65535, 32767 in the middle) and buttons (bit 0 = button 1).</summary>
public readonly record struct ScnJoystick(int X, int Y, int Buttons);

/// <summary>A rectangle of the screen, (L, T) included to (R, B) excluded; empty when R &lt;= L or B &lt;= T.</summary>
public readonly record struct ScreenArea(int L, int T, int R, int B)
{
    public bool IsEmpty => R <= L || B <= T;

    public int Width => R - L;

    public int Height => B - T;

    /// <summary>The smallest rectangle holding both.</summary>
    public ScreenArea Union(ScreenArea other) =>
        IsEmpty ? other : other.IsEmpty ? this : new(Math.Min(L, other.L), Math.Min(T, other.T), Math.Max(R, other.R), Math.Max(B, other.B));

    /// <summary>The part inside (0, 0)-(width, height).</summary>
    public ScreenArea Clip(int width, int height) => new(Math.Max(L, 0), Math.Max(T, 0), Math.Min(R, width), Math.Min(B, height));
}
