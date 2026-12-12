// The game with fingers (phones and tablets): the games are made for a mouse and a keyboard, so a
// finger stands in for both.
//   - Touching moves the pointer there without pressing (the menus light the item under it);
//     lifting the finger soon after, where it went down, clicks there. The click is counted in
//     the game's frames, not in time, since the scripts read the buttons once a frame and a
//     phone's frame may take 100 ms: the pointer stays there 2 frames, then the left button is
//     down for 2 frames (GameThread.Schedule). Two taps close together are a double click.
//   - Holding the finger still for 0.3 s presses the left button there until it is lifted (a
//     movie skipped by holding the button, text that goes on while it is held).
//   - Moving the finger further than a few pixels presses the left button where it went down and
//     drags (sliders, scroll bars) until it is lifted.
//   - Two fingers moved up or down turn the wheel: down is a turn away (the backlog opens), up a
//     turn towards. Two fingers that do not move do nothing, and neither does holding a finger
//     still: the game's menu (a right click) is the bar's Menu button and Back, so that a hand
//     resting on the screen does not open it.
//   - Android's Back button is a right click while a game plays; on the home screen it leaves.
// A bar of buttons on the right, over the black beside the picture when there is room, does what
// the keyboard does in the games: Menu (right click), Auto ('A', AUTO on / off), Skip (hold to
// skip, as Ctrl on desktop), Log (a turn of the wheel away), Aa (the size of a translation's
// letters: − / +, kept for the game) and Exit (as the window's X: the scripts are asked);
// its arrow folds it away. It shows from the start where the screen is the only input
// (PlayerPlatform.Touch), elsewhere once a finger touches the game.

using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;
using OpenShiina.Game;
using OpenShiina.Scripting;
using OpenShiina.Localization;

namespace OpenShiina.App;

public sealed partial class GameView
{
    // How far a finger may wander and still tap (device independent pixels), how close two taps
    // make a double click, and how far two fingers go for a turn of the wheel
    private const double TouchSlop = 12, DoubleTapSlop = 24, WheelStep = 48;
    private const long DoubleTapMilliseconds = 400;
    // A click in the game's frames: the pointer there before the button goes down, the button down
    private const int HoverFrames = 2, ClickFrames = 2;
    // How long a finger held still waits before it holds the left button
    private static readonly TimeSpan HoldTime = TimeSpan.FromMilliseconds(300);

    // The finger that leads (and a second one), where it went down, and what it is doing (a
    // drag or a hold keeps the left button down; the game's thread reads them for a click's end)
    private IPointer? m_finger, m_secondFinger;
    private Point m_fingerStart, m_fingerLast;
    private volatile bool m_dragging, m_holding;
    private bool m_twoFingers;
    // Which press a hold's timer belongs to (a lift or a second finger makes it stale)
    private int m_holdPress;
    private double m_wheelRest;
    private long m_lastTapTime = long.MinValue;
    private Point m_lastTap;

    private bool m_touchSeen;
    private bool m_barFolded;
    private StackPanel? m_barButtons;
    private Button? m_barFold;
    private Border? m_bar;
    private Border? m_textSizePanel;
    private TextBlock? m_textSizeValue;
    private Button? m_textSizeDown, m_textSizeUp;
    private IDisposable? m_textSizeHide;
    private IDisposable? m_keepAwake;

    private Control TouchBar()
    {
        Button Make(string text, Action action)
        {
            var button = new Button
            {
                Content = text, Width = 64, Height = 44, Padding = new Thickness(0), FontSize = 14,
                HorizontalContentAlignment = HorizontalAlignment.Center, VerticalContentAlignment = VerticalAlignment.Center,
                Background = Brushes.Transparent, Foreground = Brushes.White, Focusable = false,
            };
            button.Click += (_, _) => action();
            return button;
        }
        var skipButton = new Button
        {
            Content = Strings.TouchSkip, Width = 64, Height = 44, Padding = new Thickness(0), FontSize = 14,
            HorizontalContentAlignment = HorizontalAlignment.Center, VerticalContentAlignment = VerticalAlignment.Center,
            Background = Brushes.Transparent, Foreground = Brushes.White, Focusable = false,
        };
        skipButton.AddHandler(PointerPressedEvent, (_, e) =>
        {
            HoldCtrl(true);
            skipButton.Background = new SolidColorBrush(Color.FromArgb(0x40, 0xFF, 0xFF, 0xFF));
            e.Pointer.Capture(skipButton);
            e.Handled = true;
        }, RoutingStrategies.Tunnel);
        skipButton.AddHandler(PointerReleasedEvent, (_, _) =>
        {
            HoldCtrl(false);
            skipButton.Background = Brushes.Transparent;
        }, RoutingStrategies.Tunnel);
        skipButton.PointerCaptureLost += (_, _) =>
        {
            HoldCtrl(false);
            skipButton.Background = Brushes.Transparent;
        };
        m_barButtons = new StackPanel
        {
            Spacing = 2,
            Children =
            {
                Make(Strings.TouchMenu, RightClick),
                Make(Strings.TouchAuto, () => TypeKey(Avalonia.Input.Key.A)),
                skipButton,
                Make(Strings.TouchLog, () => Wheel(1)),
                Make(Strings.TouchTextSize, ToggleTextSizePanel),
                Make(Strings.TouchExit, () => AllowClose()),
            },
        };
        m_barFold = Make("›", () =>
        {
            m_barFolded = !m_barFolded;
            UpdateTouchBar();
        });
        m_bar = new Border
        {
            Background = new SolidColorBrush(Color.FromArgb(0x90, 0x10, 0x10, 0x14)),
            CornerRadius = new CornerRadius(10),
            Padding = new Thickness(2),
            Margin = new Thickness(0, 0, 8, 0),
            HorizontalAlignment = HorizontalAlignment.Right,
            VerticalAlignment = VerticalAlignment.Center,
            Opacity = 0.85,
            IsVisible = false,
            Child = new StackPanel { Spacing = 2, Children = { m_barFold, m_barButtons } },
        };
        return m_bar;
    }

    private Control TextSizePanel()
    {
        Button StepButton(string text, Action action)
        {
            var button = new Button
            {
                Content = text, Width = 44, Height = 44, Padding = new Thickness(0), FontSize = 16,
                HorizontalContentAlignment = HorizontalAlignment.Center, VerticalContentAlignment = VerticalAlignment.Center,
                Background = Brushes.Transparent, Foreground = Brushes.White, Focusable = false,
            };
            button.Click += (_, _) => action();
            return button;
        }
        m_textSizeDown = StepButton("−", () => StepTextSize(-1));
        m_textSizeUp = StepButton("+", () => StepTextSize(+1));
        m_textSizeValue = new TextBlock
        {
            Foreground = Brushes.White, FontSize = 14, MinWidth = 56,
            TextAlignment = TextAlignment.Center, VerticalAlignment = VerticalAlignment.Center,
        };
        m_textSizePanel = new Border
        {
            Background = new SolidColorBrush(Color.FromArgb(0x90, 0x10, 0x10, 0x14)),
            CornerRadius = new CornerRadius(10),
            Padding = new Thickness(4),
            Margin = new Thickness(0, 0, 8 + 64 + 8 + 4, 0),
            HorizontalAlignment = HorizontalAlignment.Right,
            VerticalAlignment = VerticalAlignment.Center,
            Opacity = 0.85,
            IsVisible = false,
            Child = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                Spacing = 2,
                Children = { m_textSizeDown, m_textSizeValue, m_textSizeUp },
            },
        };
        return m_textSizePanel;
    }

    private void ToggleTextSizePanel()
    {
        if (m_textSizePanel == null || m_session == null)
            return;
        if (m_textSizePanel.IsVisible)
        {
            HideTextSizePanel();
            return;
        }
        ShowTextSizeValue();
        m_textSizePanel.IsVisible = true;
        RestartTextSizeHide();
    }

    private void HideTextSizePanel()
    {
        m_textSizeHide?.Dispose();
        m_textSizeHide = null;
        if (m_textSizePanel != null)
            m_textSizePanel.IsVisible = false;
    }

    private void RestartTextSizeHide()
    {
        m_textSizeHide?.Dispose();
        m_textSizeHide = DispatcherTimer.RunOnce(HideTextSizePanel, TimeSpan.FromSeconds(4));
    }

    private void ShowTextSizeValue()
    {
        if (m_session == null || m_textSizeValue == null || m_textSizeDown == null || m_textSizeUp == null)
            return;
        int size = m_session.TranslationTextSize;
        m_textSizeValue.Text = $"{size}%";
        m_textSizeDown.IsEnabled = size > PlayerSettings.TranslationTextSteps[0];
        m_textSizeUp.IsEnabled = size < PlayerSettings.TranslationTextSteps[^1];
    }

    private void StepTextSize(int step)
    {
        if (StepGameTextSize(step) == null)
            return;
        ShowTextSizeValue();
        RestartTextSizeHide();
    }

    /// <summary>
    /// The size of a translation's letters a step up or down (0: the default), kept for the game
    /// in settings.json and set in the engine; the size now, null without a game. Shared with
    /// Alt + / - (GameView.cs, ChangeTextSize).
    /// </summary>
    private int? StepGameTextSize(int step)
    {
        if (m_session is not { } session)
            return null;
        var settings = PlayerSettings.Load();
        int size = settings.StepTextSize(session.Data.SchemeName, step);
        settings.Save();
        session.SetTranslationTextSize(size);
        return size;
    }

    /// <summary>Hold or release Ctrl (VK_CONTROL) for hold-to-skip on touch.</summary>
    private void HoldCtrl(bool down)
    {
        if (m_session is not { } session)
            return;
        // VK_LCONTROL = 0xA2, VK_CONTROL = 0x11
        session.Input.Press(Avalonia.Input.Key.LeftCtrl, down);
        session.PostMessage(down ? ScnMessage.KeyDown : ScnMessage.KeyUp, 0x11, ScnMessage.Key(0, down, false));
    }

    private void UpdateTouchBar()
    {
        if (m_bar == null || m_barButtons == null || m_barFold == null)
            return;
        m_bar.IsVisible = m_session != null && (PlayerPlatform.Touch || m_touchSeen);
        m_barButtons.IsVisible = !m_barFolded;
        m_barFold.Content = m_barFolded ? "‹" : "›";
        if (!m_bar.IsVisible || m_barFolded)
            HideTextSizePanel();
    }

    /// <summary>A game started or ended: the bar, the system bars and keeping the screen on (phones and tablets).</summary>
    private async void TouchSession(bool playing)
    {
        ResetTouch();
        UpdateTouchBar();
        if (!PlayerPlatform.Touch || TopLevel.GetTopLevel(this) is not { } top)
            return;
        // Edge to edge and no system bars in both the library and the game
        if (top.InsetsManager is { } insets)
        {
            insets.DisplayEdgeToEdgePreference = true;
            insets.IsSystemBarVisible = false;
            insets.SystemBarColor = Colors.Transparent;
        }
        m_keepAwake?.Dispose();
        m_keepAwake = null;
        if (playing)
        {
            try
            {
                var keepAwake = await top.RequestPlatformInhibition(PlatformInhibitionType.AppSleep, Strings.PlayingAGame);
                if (m_session != null && m_keepAwake == null)
                    m_keepAwake = keepAwake;
                else
                    keepAwake.Dispose();
            }
            catch (Exception)
            {
                // The screen may go dark on its own
            }
        }
    }

    /// <summary>Android's Back: a right click while a game plays (else the platform's own: leaving).</summary>
    private void OnBackRequested(object? sender, Avalonia.Interactivity.RoutedEventArgs e)
    {
        // Home: back from the settings to the library (else the system's: the app goes)
        if (m_session == null)
        {
            e.Handled = m_library.CloseSettings();
            return;
        }
        e.Handled = true;
        RightClick();
    }

    /// <summary>A point of the image as a point of the game's picture, or null before the picture is placed.</summary>
    private (int X, int Y)? GamePoint(Point p)
    {
        if (m_session == null)
            return null;
        var (scale, left, top) = Placement(m_session);
        if (scale <= 0)
            return null;
        return ((int)Math.Floor((p.X - left) / scale), (int)Math.Floor((p.Y - top) / scale));
    }

    /// <summary>The pointer goes to <paramref name="p"/> (of the image); its point in the game.</summary>
    private int MoveTo(Point p)
    {
        if (m_session == null || GamePoint(p) is not { } point)
            return 0;
        m_session.Input.Position = point;
        return ScnMessage.Point(point.X, point.Y);
    }

    private int CurrentPoint()
    {
        if (m_session == null)
            return 0;
        var (x, y) = m_session.Input.Position;
        return ScnMessage.Point(x, y);
    }

    private void Touch(PointerEventArgs e)
    {
        if (m_session == null)
            return;
        if (!m_touchSeen)
        {
            m_touchSeen = true;
            UpdateTouchBar();
        }
        var p = e.GetCurrentPoint(m_image).Position;
        if (e.RoutedEvent == PointerPressedEvent)
        {
            if (m_finger == null)
            {
                m_finger = e.Pointer;
                m_fingerStart = m_fingerLast = p;
                m_dragging = m_twoFingers = false;
                m_wheelRest = 0;
                e.Pointer.Capture(m_image);
                MoveTo(p);
                int press = ++m_holdPress;
                DispatcherTimer.RunOnce(() =>
                {
                    if (press == m_holdPress && m_finger != null && !m_dragging && !m_twoFingers)
                        Hold();
                }, HoldTime);
            }
            else if (m_secondFinger == null && !m_dragging && !m_holding)
            {
                // Two fingers: the wheel when they move, nothing (no click either) when they lift
                m_secondFinger = e.Pointer;
                m_twoFingers = true;
                m_holdPress++;
                e.Pointer.Capture(m_image);
            }
        }
        else if (e.RoutedEvent == PointerMovedEvent)
        {
            if (e.Pointer != m_finger)
                return;
            if (m_twoFingers)
            {
                m_wheelRest += p.Y - m_fingerLast.Y;
                while (Math.Abs(m_wheelRest) >= WheelStep)
                {
                    // Fingers going down pull the text down: a turn away (back to earlier lines)
                    int turn = m_wheelRest > 0 ? 1 : -1;
                    Wheel(turn);
                    m_wheelRest -= turn * WheelStep;
                }
            }
            else if (m_dragging)
                MoveTo(p);
            else if (Distance(p, m_fingerStart) > TouchSlop)
            {
                // A drag: the button goes down where the finger did (a hold has it down already),
                // then follows it
                m_holdPress++;
                if (!m_holding)
                    LeftButton(m_session, true, MoveTo(m_fingerStart));
                m_dragging = true;
                m_holding = false;
                MoveTo(p);
            }
            m_fingerLast = p;
        }
        else if (e.RoutedEvent == PointerReleasedEvent)
        {
            if (e.Pointer == m_secondFinger)
            {
                m_secondFinger = null;
                return;
            }
            if (e.Pointer != m_finger)
                return;
            m_holdPress++;
            if (m_dragging)
                LeftButton(m_session, false, MoveTo(p));
            else if (m_holding)
                LeftButton(m_session, false, CurrentPoint());
            else if (!m_twoFingers)
                Tap(m_fingerStart);
            m_finger = null;
            m_dragging = m_holding = false;
        }
    }

    /// <summary>A finger held still: the left button down where it is, until it lifts or drags.</summary>
    private void Hold()
    {
        if (m_session is not { } session)
            return;
        m_holding = true;
        // The pointer has been there since the finger went down
        LeftButton(session, true, CurrentPoint());
    }

    /// <summary>The left button down or up at <paramref name="point"/>, before the game's next frame.</summary>
    private static void LeftButton(GameSession session, bool down, int point) =>
        session.Schedule((0, vm =>
        {
            session.Input.Buttons = down ? 1 : 0;
            vm.WindowMessage(down ? ScnMessage.LButtonDown : ScnMessage.LButtonUp, down ? 1 : 0, point);
        }));

    /// <summary>The system took the finger away (a gesture of its own): a drag lets go.</summary>
    private void TouchLost(IPointer pointer)
    {
        if (pointer == m_secondFinger)
            m_secondFinger = null;
        if (pointer != m_finger)
            return;
        m_holdPress++;
        if ((m_dragging || m_holding) && m_session != null)
            LeftButton(m_session, false, CurrentPoint());
        m_finger = null;
        m_dragging = m_holding = false;
    }

    private void ResetTouch()
    {
        m_finger = m_secondFinger = null;
        m_dragging = m_holding = m_twoFingers = false;
        m_holdPress++;
        m_lastTapTime = long.MinValue;
    }

    /// <summary>
    /// A left click at <paramref name="p"/> (of the image): the pointer there now, the button down
    /// <see cref="HoverFrames"/> frames later and up <see cref="ClickFrames"/> frames after that.
    /// </summary>
    private void Tap(Point p)
    {
        if (m_session is not { } session || GamePoint(p) is not { } at)
            return;
        int point = MoveTo(p);
        long now = Environment.TickCount64;
        bool second = now - m_lastTapTime < DoubleTapMilliseconds && Distance(p, m_lastTap) < DoubleTapSlop;
        // A double click is the second of two clicks (as Windows sends it); a third starts again
        m_lastTapTime = second ? long.MinValue : now;
        m_lastTap = p;
        session.Schedule(
            (HoverFrames, vm =>
            {
                // Where the finger tapped, should another finger have moved the pointer since
                session.Input.Position = at;
                session.Input.Buttons = 1;
                vm.WindowMessage(second ? ScnMessage.LButtonDoubleClick : ScnMessage.LButtonDown, 1, point);
            }),
            (HoverFrames + ClickFrames, vm =>
            {
                // A drag or a hold that started since keeps its button
                if (!m_dragging && !m_holding)
                    session.Input.Buttons = 0;
                vm.WindowMessage(ScnMessage.LButtonUp, 0, point);
            }));
    }

    /// <summary>A right click where the pointer is: the button down for <see cref="ClickFrames"/> frames.</summary>
    private void RightClick()
    {
        if (m_session is not { } session)
            return;
        int point = CurrentPoint();
        session.Schedule(
            (0, vm =>
            {
                session.Input.Buttons = 2;
                vm.WindowMessage(ScnMessage.RButtonDown, 2, point);
            }),
            (ClickFrames, vm =>
            {
                if (!m_dragging && !m_holding)
                    session.Input.Buttons = 0;
                vm.WindowMessage(ScnMessage.RButtonUp, 0, point);
            }));
    }

    /// <summary>Turns of the wheel where the pointer is: 1 away from the user, -1 towards.</summary>
    private void Wheel(int turns) =>
        m_session?.PostMessage(ScnMessage.MouseWheel, turns * 120 << 16, CurrentPoint());

    /// <summary>A key pressed and let go, as the keyboard would: down for <see cref="ClickFrames"/> frames.</summary>
    private void TypeKey(Key key)
    {
        if (m_session is not { } session)
            return;
        int vk = VirtualKeys.From(key);
        session.Schedule(
            (0, vm =>
            {
                session.Input.Press(key, true);
                vm.WindowMessage(ScnMessage.KeyDown, vk, ScnMessage.Key(0, true, false));
            }),
            (ClickFrames, vm =>
            {
                session.Input.Press(key, false);
                vm.WindowMessage(ScnMessage.KeyUp, vk, ScnMessage.Key(0, false, false));
            }));
    }

    private static double Distance(Point a, Point b) => Math.Sqrt((a.X - b.X) * (a.X - b.X) + (a.Y - b.Y) * (a.Y - b.Y));
}
