// The Avalonia application: on the desktop a window with the game view (its title, full screen
// and size follow the game; a folder on the command line starts that game at once; a game that
// ends goes back to the home screen), on phones and tablets the game view alone.

using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Media;
using Avalonia.Themes.Fluent;
using OpenShiina.Localization;

namespace OpenShiina.App;

public sealed class OpenShiinaApplication : Application
{
    /// <summary>OpenShiina's logo as a window's icon (the tools' windows use it too).</summary>
    public static WindowIcon? Logo()
    {
        using var stream = typeof(OpenShiinaApplication).Assembly.GetManifestResourceStream("OpenShiina.App.icon.png");
        return stream == null ? null : new WindowIcon(stream);
    }

    /// <summary>
    /// The program's name in the Mac's menu bar ("Hide OpenShiina"; "Avalonia Application" without it),
    /// and a menu of its own there, so that Avalonia does not add its "About Avalonia".
    /// </summary>
    public static void NameMenu(Application application, string name)
    {
        application.Name = name;
        if (OperatingSystem.IsMacOS())
            NativeMenu.SetMenu(application, new NativeMenu());
    }

    /// <summary>
    /// A desktop window around a game view: its title, full screen and size follow the game, and
    /// its X asks the game first (OpenShiina Tools plays its games in such a window too).
    /// </summary>
    public static void HostGame(Window window, GameView view)
    {
        PlayerTheme.Follow(window);
        view.TitleChanged += title => window.Title = title;
        view.FullScreenChanged += full => window.WindowState = full ? WindowState.FullScreen : WindowState.Normal;
        // A game opens a game pixel to a screen pixel (Avalonia sizes in device-independent
        // units: a screen scaled to 125% would stretch the picture), smaller only where it
        // does not fit the screen's working area, in the middle of that screen
        view.GameSizeChanged += (width, height) =>
        {
            if (window.WindowState != WindowState.Normal)
                return;
            var screen = window.Screens.ScreenFromWindow(window) ?? window.Screens.Primary;
            double scale = screen?.Scaling ?? window.RenderScaling;
            double w = width / scale, h = height / scale;
            if (screen != null)
            {
                var area = screen.WorkingArea;
                double room = Math.Min((area.Width / scale - 16) / w, (area.Height / scale - 48) / h);
                if (room < 1)
                {
                    w *= room;
                    h *= room;
                }
                window.Width = w;
                window.Height = h;
                window.Position = new PixelPoint(area.X + (int)((area.Width - w * scale) / 2), area.Y + (int)((area.Height - h * scale) / 2));
            }
            else
            {
                window.Width = w;
                window.Height = h;
            }
        };
        // The X while a game plays goes back to the home screen; on the home screen it closes
        window.Closing += (_, e) =>
        {
            if (view.AllowClose())
                view.Close();
            else
                e.Cancel = true;
        };
    }

    public override void Initialize()
    {
        Game.StartupLog.Mark("Avalonia: the application initialises");
        NameMenu(this, "OpenShiina");
        Game.StartupLog.Mark("Avalonia: the theme loads");
        // Fluent's controls in the colours of the theme the settings name (PlayerTheme.cs), the
        // screens in their language (Localization/Languages.cs)
        var settings = Game.PlayerSettings.Load();
        Languages.Apply(settings.Language);
        Styles.Add(PlayerTheme.Fluent());
        PlayerTheme.Apply(this, settings.Theme);
        Game.StartupLog.Mark("Avalonia: the theme loaded");
    }

    public override void OnFrameworkInitializationCompleted()
    {
        Game.StartupLog.Mark("Avalonia's framework ready");
        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            var view = new GameView();
            var window = new Window
            {
                Title = "OpenShiina",
                Icon = Logo(),
                Content = view,
                Width = 800,
                Height = 600,
                Background = Brushes.Black,
                WindowStartupLocation = WindowStartupLocation.CenterScreen,
            };
            HostGame(window, view);
            desktop.MainWindow = window;
            if (desktop.Args is [var folder, ..] && folder.Length > 0)
                window.Opened += async (_, _) => await view.OpenAsync(folder);
        }
        else if (ApplicationLifetime is ISingleViewApplicationLifetime single)
        {
            single.MainView = new GameView();
        }
        base.OnFrameworkInitializationCompleted();
    }
}
