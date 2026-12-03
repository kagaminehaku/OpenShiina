using System.Runtime.InteropServices;

namespace OpenShiina.Native;

/// <summary>
/// The functions of native/include/openshiina.h as they are; <see cref="NativeEngine"/> is what to use.
/// </summary>
internal static unsafe partial class EngineApi
{
    private const string Library = "openshiina_engine";

    /// <summary>OS_VERSION: the version of openshiina.h these declarations are.</summary>
    public const int Version = 1;

    [StructLayout(LayoutKind.Sequential)]
    public struct Callbacks
    {
        public int Size;
        public nint User;
        public delegate* unmanaged<nint, byte*, void> Log;
        public delegate* unmanaged<nint, byte*, void> SetTitle;
        public delegate* unmanaged<nint, int, void> SetFullScreen;
        public delegate* unmanaged<nint, byte*, byte*, int, int> MessageBox;
        public delegate* unmanaged<nint, int, int, void> SetMouse;
        public delegate* unmanaged<nint, int, void> ShowPointer;
        public delegate* unmanaged<nint, FontRequest*, int> FontCreate;
        public delegate* unmanaged<nint, int, void> FontDelete;
        public delegate* unmanaged<nint, int, byte*, int, int*, int*, void> FontExtent;
        public delegate* unmanaged<nint, int, int> FontAscent;
        public delegate* unmanaged<nint, int, int, Glyph*, byte*, int, int> FontGlyph;
        public delegate* unmanaged<nint, byte*, int, int> FontAddMemory;
        public delegate* unmanaged<nint, int, int*, byte**, void> FontGaiji;
        public delegate* unmanaged<nint, byte*, int, int> FontFaces;
    }

    /// <summary>os_font_request: CreateFontA's arguments, the face in UTF-8.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct FontRequest
    {
        public int Height, Width, Escapement, Orientation, Weight;
        public int Italic, Underline, StrikeOut, CharSet, Quality, PitchAndFamily;
        public byte* Face;
    }

    /// <summary>os_glyph: GetGlyphOutline's metrics and the bits' row pitch.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct Glyph
    {
        public int BlackBoxX, BlackBoxY, OriginX, OriginY, CellIncX, CellIncY, Pitch;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct Area
    {
        public int Left, Top, Right, Bottom;
    }

    [LibraryImport(Library, EntryPoint = "os_version")]
    public static partial int OsVersion();

    [LibraryImport(Library, EntryPoint = "os_create", StringMarshalling = StringMarshalling.Utf8)]
    public static partial nint Create(int version, Callbacks* callbacks, string dataFolder, string gameFolder, string savesRoot, byte* error,
                                      int errorSize);

    [LibraryImport(Library, EntryPoint = "os_destroy")]
    public static partial void Destroy(nint engine);

    [LibraryImport(Library, EntryPoint = "os_frame")]
    public static partial int Frame(EngineHandle engine, uint milliseconds);

    [LibraryImport(Library, EntryPoint = "os_message")]
    public static partial int Message(EngineHandle engine, uint message, nint wParam, nint lParam);

    [LibraryImport(Library, EntryPoint = "os_picture")]
    public static partial byte* Picture(EngineHandle engine, out int width, out int height, out int stride, out Area changed);

    [LibraryImport(Library, EntryPoint = "os_mix")]
    public static partial void Mix(EngineHandle engine, float* samples, int frames);

    [LibraryImport(Library, EntryPoint = "os_set", StringMarshalling = StringMarshalling.Utf8)]
    public static partial int Set(EngineHandle engine, string setting, string value);

    [LibraryImport(Library, EntryPoint = "os_report", StringMarshalling = StringMarshalling.Utf8)]
    public static partial int Report(EngineHandle engine, string what, byte* buffer, int size);
}
