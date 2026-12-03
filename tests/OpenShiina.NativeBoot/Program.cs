// nativeboot: ScnBoot's run of a game on the C++ engine (native/include/openshiina.h through
// OpenShiina.Native), in its test mode: the clock 1/60 s a frame, the saves in ScnBoot's temporary
// folder (the scripts keep its path in their memory), music never decoded. With a picture folder
// the window's picture is saved as frame_NNNN.png every n frames and at the end, as ScnBoot saves
// it, so native/tools/scnrun/screencompare.py compares the two folders pixel for pixel.
//
//   nativeboot <game folder> <frames> [picture folder] [every]
//   NATIVEBOOT_DATA: the folder of Formats.Json and ScnOps (default: the repository's
//   src/OpenShiina.Core/Data); SCNBOOT_PRESS ("frame:key[:frames],...") and SCNBOOT_MOUSE
//   ("frame:x,y[:buttons[:frames]];...") as ScnBoot's.
using System.Diagnostics;
using OpenShiina.Formats;
using OpenShiina.Native;

if (args.Length < 2)
{
    Console.WriteLine("nativeboot <game folder> <frames> [picture folder] [every]");
    return 2;
}
string folder = args[0];
int frames = int.Parse(args[1]);
string? pictures = args.Length > 2 && args[2].Length > 0 ? args[2] : null;
int every = args.Length > 3 ? int.Parse(args[3]) : 10;
if (pictures != null)
    Directory.CreateDirectory(pictures);

string? data = Environment.GetEnvironmentVariable("NATIVEBOOT_DATA");
for (var d = new DirectoryInfo(AppContext.BaseDirectory); data == null && d != null; d = d.Parent)
    if (Directory.Exists(Path.Combine(d.FullName, "src", "OpenShiina.Core", "Data", "ScnOps")))
        data = Path.Combine(d.FullName, "src", "OpenShiina.Core", "Data");
if (data == null)
{
    Console.WriteLine("No data folder (Formats.Json and ScnOps): set NATIVEBOOT_DATA.");
    return 1;
}
if (NativeEngine.LibraryVersion() is not { } version)
{
    Console.WriteLine("openshiina_engine could not be loaded (build it: native, MinGW UCRT64).");
    return 1;
}

// SCNBOOT_PRESS: "frame:key[:frames],..." keys held from that frame (3 frames by default)
var presses = (Environment.GetEnvironmentVariable("SCNBOOT_PRESS") ?? "").Split(',', StringSplitOptions.RemoveEmptyEntries)
    .Select(item => item.Split(':'))
    .Select(p => (From: int.Parse(p[0]),
                  Key: p[1].StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? Convert.ToInt32(p[1][2..], 16) : int.Parse(p[1]),
                  Frames: p.Length > 2 ? int.Parse(p[2]) : 3))
    .ToList();
// SCNBOOT_MOUSE: "frame:x,y[:buttons[:frames]];..." the mouse there from that frame, the buttons
// (1 left, 2 right, 4 middle) held so many frames (3 by default)
var mouse = (Environment.GetEnvironmentVariable("SCNBOOT_MOUSE") ?? "").Split(';', StringSplitOptions.RemoveEmptyEntries)
    .Select(item => item.Split(':'))
    .Select(p =>
    {
        int from = int.Parse(p[0]);
        var xy = p[1].Split(',');
        return (From: from, X: int.Parse(xy[0]), Y: int.Parse(xy[1]), Buttons: p.Length > 2 ? int.Parse(p[2]) : 0,
                To: from + (p.Length > 3 ? int.Parse(p[3]) : 3) - 1);
    })
    .OrderBy(m => m.From)
    .ToList();
(int Bit, int Down, int Up)[] buttons = [(1, 0x0201, 0x0202), (2, 0x0204, 0x0205), (4, 0x0207, 0x0208)];

using var engine = NativeEngine.Create(data, folder, Path.Combine(Path.GetTempPath(), "openshiina-scnboot"), new Host());
engine.Set("test", "1");
Console.WriteLine($"{engine.Report("game")}, engine v{engine.Report("engine")}, library version {version}");

int frame = 0;
var watch = Stopwatch.StartNew();
for (; frame < frames; frame++)
{
    foreach (var p in presses)
    {
        if (p.From == frame)
            engine.Message(0x0100, p.Key, 1);
        if (p.From + p.Frames == frame)
            engine.Message(0x0101, p.Key, unchecked((int)0xC0000001));
    }
    // (as ScnBoot: the mouse where the last item that started says, its buttons' messages after the keys')
    if (mouse.LastOrDefault(m => m.From <= frame) is { From: >= 0 } at && mouse.Count > 0 && mouse[0].From <= frame)
    {
        nint point = (at.Y << 16) | (at.X & 0xFFFF);
        engine.Message(0x0200, 0, point);
        foreach (var m in mouse)
            foreach (var (bit, down, up) in buttons)
            {
                if ((m.Buttons & bit) == 0)
                    continue;
                if (m.From == frame)
                    engine.Message(down, bit, point);
                if (m.To + 1 == frame)
                    engine.Message(up, 0, point);
            }
    }
    var result = engine.Frame((uint)(frame * 1000L / 60));
    if (result == NativeFrame.Error)
    {
        Console.WriteLine($"Script error at frame {frame}: {engine.Report("error")}");
        return 1;
    }
    if (result == NativeFrame.Ended)
    {
        Console.WriteLine($"The scripts quit after {frame} frames.");
        break;
    }
    if (pictures != null && frame % every == 0)
        SaveScreen(frame);
}
if (frame == frames)
    Console.WriteLine($"Still running after {frames} frames.");
if (pictures != null)
    SaveScreen(frame);
Console.WriteLine($"{frame} frames in {watch.Elapsed.TotalSeconds:F2} s");
return 0;

void SaveScreen(int n)
{
    var pixels = engine.Picture(out int w, out int h, out int stride, out _);
    var rgb = new byte[w * h * 3];
    for (int y = 0; y < h; y++)
        pixels.Slice(y * stride, w * 3).CopyTo(rgb.AsSpan(y * w * 3));
    File.WriteAllBytes(Path.Combine(pictures!, $"frame_{n:D4}.png"), PngEncoder.Encode(new PixelImage(w, h, PixelLayout.Bgr24, rgb)));
}

sealed class Host : INativeEngineHost
{
    public void Log(string line) => Console.WriteLine($"  {line}");
    public void SetTitle(string title) => Console.WriteLine($"  [title] {title}");
    public void SetFullScreen(bool fullScreen) => Console.WriteLine($"  [full screen] {fullScreen}");
    public OpenShiina.Scripting.IScnFonts? Fonts { get; } =
        Environment.GetEnvironmentVariable("BOOT_FONTS") == "skia" ? new OpenShiina.App.SkiaFonts() : null;
}
