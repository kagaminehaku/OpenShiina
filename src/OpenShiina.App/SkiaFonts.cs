// IScnFonts with SkiaSharp (which Avalonia draws with on every platform), in place of Windows GDI:
// CreateFontA, GetTextExtentPoint32A, GetTextMetricsA and GetGlyphOutlineA with GGO_GRAY8_BITMAP.
// The glyph shapes come from the system's fonts, so text is close to the game's but not pixel for
// pixel. A face the system lacks (the games ask for ＭＳ ゴシック) is replaced by a Japanese font
// that is there - a fixed-pitch one for a gothic, a serif one for a mincho - sized and measured as
// MS Gothic is (its cell is its em, ascent 0.859 em, average width half an em), since the games
// lay their text out for it; a character a face lacks comes from a font that has it. Fonts the
// scripts add from their archives (AddFontMemResourceEx: Libra of the Vampire Princess's Noto
// Serif, Roboto...) are found by their family name before the system's.
//
// GDI's terms, as the engine uses them: a font's height > 0 is the cell height (ascent + descent),
// < 0 the em height; a width other than 0 stretches the font to that average character width. A
// glyph is its black box (the smallest rectangle around its ink) in 65 levels of coverage (0-64),
// rows padded to 4 bytes, placed by its origin (left of the box from the pen, top of the box above
// the baseline) and followed by its advance.
//
// The gaiji of translated scenarios (ScnGaiji) are measured and drawn with a Latin face that has
// every Vietnamese letter (Segoe UI, Arial, ... or one the system matches), its cell the font's
// scaled by TranslationScale (the reader's choice); text without them is as before.
//
// A Chinese translation that rewrote the scenarios in Big5 or GBK (CodePage 950 / 936, played on a
// Chinese Windows) has its text decoded in that code page, and a Chinese face stands in.

using System.Text;
using OpenShiina.IO;
using OpenShiina.Scripting;
using SkiaSharp;

namespace OpenShiina.App;

public sealed class SkiaFonts : IScnFonts, IDisposable
{
    // Japanese faces to use when the one asked for is missing, by how close they are to MS Gothic
    // (fixed pitch first) and to MS Mincho
    private static readonly string[] s_gothic =
    [
        "MS Gothic", "ＭＳ ゴシック", "Noto Sans Mono CJK JP", "Source Han Mono", "IPAGothic", "TakaoGothic", "VL Gothic",
        "Osaka－等幅", "Osaka-Mono", "Noto Sans CJK JP", "Noto Sans JP", "Source Han Sans JP", "IPAexGothic", "Hiragino Sans",
        "Hiragino Kaku Gothic ProN", "Yu Gothic", "Meiryo", "Droid Sans Japanese",
    ];
    private static readonly string[] s_mincho =
    [
        "MS Mincho", "ＭＳ 明朝", "IPAMincho", "TakaoMincho", "Noto Serif CJK JP", "Noto Serif JP", "Source Han Serif JP",
        "IPAexMincho", "Hiragino Mincho ProN", "Yu Mincho",
    ];
    // Those of a Chinese translation's text, traditional (Big5) and simplified (GBK), fixed pitch first
    private static readonly string[] s_hant =
    [
        "MingLiU", "細明體", "PMingLiU", "Noto Sans Mono CJK TC", "Noto Sans CJK TC", "Noto Sans TC", "Source Han Sans TC",
        "Microsoft JhengHei", "PingFang TC", "Heiti TC",
    ];
    private static readonly string[] s_hans =
    [
        "NSimSun", "新宋体", "SimSun", "Noto Sans Mono CJK SC", "Noto Sans CJK SC", "Noto Sans SC", "Source Han Sans SC",
        "Microsoft YaHei", "PingFang SC", "Heiti SC",
    ];

    // MS Gothic's measures, in ems
    private const float StandInAscent = 0.859f, StandInAverageWidth = 0.5f;

    private Encoding m_text = Encodings.cp932;
    private int m_codePage = 932;
    private readonly Dictionary<int, Font> m_fonts = new();
    private readonly Dictionary<string, (SKTypeface, bool)> m_faces = new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<int, SKTypeface?> m_fallbacks = new();
    // The faces of font files the scripts added (AddFontMemResourceEx), found before the system's
    private readonly List<SKTypeface> m_memoryFaces = new();
    // Their family names (FamilyNames), the faces in the same order
    private readonly List<string[]> m_memoryFamilies = new();
    private readonly Font m_system;
    private int m_next = 1;

    private sealed class Font(SKFont skia, int ascent, int descent, SKFontStyle style)
    {
        public readonly SKFont Skia = skia;
        public readonly int Ascent = ascent, Descent = descent;
        // The weight and slant the scripts asked for (the face found may lack them)
        public readonly SKFontStyle Style = style;
        // The bold made where the face is lighter than asked for (FakeBold): the outline's stroke width
        public readonly float Bold = FakeBold(skia, style);
        public readonly Dictionary<int, ScnGlyph> Glyphs = new();
        // for gaiji, made when first needed
        public SKFont? Latin;
        public float LatinBold;
    }

    // Latin faces for the gaiji of translations, in order
    private static readonly string[] s_latinFaces =
        ["Segoe UI", "Arial", "Helvetica Neue", "Helvetica", "Roboto", "Noto Sans", "DejaVu Sans", "Liberation Sans"];
    // The Latin face of each weight and slant
    private readonly Dictionary<(int, SKFontStyleSlant), SKTypeface> m_latinFaces = new();
    // Faces for characters of translations the Latin face lacks (♥, ♪...)
    private readonly Dictionary<int, SKTypeface?> m_latinFallbacks = new();

    /// <inheritdoc/>
    public IReadOnlyDictionary<int, string>? Gaiji { get; set; }

    /// <summary>
    /// The code page of the game's text (os_report "code_page"): 932, or 950 (Big5) / 936 (GBK) for a
    /// Chinese translation. Its characters are decoded in it and a Chinese face stands in for the
    /// one asked for; a translation's gaiji are Shift-JIS's alone. Set before the first font.
    /// </summary>
    public int CodePage
    {
        get => m_codePage;
        set
        {
            m_codePage = value;
            m_text = value == 932 ? Encodings.cp932 : Encoding.GetEncoding(value);
            m_faces.Clear();
            m_fallbacks.Clear();
        }
    }

    // The language a face is matched for: the text's
    private string TextLanguage => m_codePage switch { 950 => "zh-Hant", 936 => "zh-Hans", _ => "ja" };

    // A translation's letters: only in Shift-JIS text (Big5 and GBK have characters at their codes)
    private IReadOnlyDictionary<int, string>? Letters => m_codePage == 932 ? Gaiji : null;

    private float m_translationScale = 1;

    /// <summary>
    /// How large a translation's letters are drawn: 1 their cell the game font's (as before), 1.2
    /// a fifth larger (PlayerSettings.TranslationTextSize). Set on the engine's thread; the Latin
    /// fonts and the glyphs made with them are made again.
    /// </summary>
    public float TranslationScale
    {
        get => m_translationScale;
        set
        {
            value = Math.Clamp(value, 0.5f, 2f);
            if (value == m_translationScale)
                return;
            m_translationScale = value;
            foreach (var f in m_fonts.Values.Append(m_system))
            {
                f.Latin?.Dispose();
                f.Latin = null;
                f.Glyphs.Clear();
            }
        }
    }

    /// <summary>
    /// The bold GDI makes for a face without one, as Skia's own (SkScalerContext's fake bold): the
    /// outline stroked 1/24 of the size wide at 9 pixels, 1/32 from 36 on; 0 when the face is as
    /// heavy as asked for. Android's Japanese faces (Noto Sans CJK) have no bold, and the games' bold
    /// text came out thin, its fill lost in its outline.
    /// </summary>
    private static float FakeBold(SKFont font, SKFontStyle wanted)
    {
        if (wanted.Weight < 600 || font.Typeface.FontStyle.Weight >= 600)
            return 0;
        float size = font.Size, t = Math.Clamp((size - 9) / (36 - 9), 0, 1);
        return size * (1 / 24f + t * (1 / 32f - 1 / 24f));
    }

    /// <summary>The Latin font for gaiji drawn with <paramref name="f"/>: its cell height the font's, its weight the one asked for.</summary>
    private SKFont Latin(Font f)
    {
        if (f.Latin != null)
            return f.Latin;
        var style = f.Style;
        if (!m_latinFaces.TryGetValue((style.Weight, style.Slant), out var face))
            m_latinFaces[(style.Weight, style.Slant)] = face =
                s_latinFaces.Select(n => Matching(SKFontManager.Default, n, style)).FirstOrDefault(t => t != null)
                ?? SKFontManager.Default.MatchCharacter(null, style, ["vi"], 'ữ')
                ?? SKTypeface.Default;
        var font = new SKFont(face, 1) { Edging = f.Skia.Edging, Subpixel = false, Hinting = f.Skia.Hinting };
        var unit = font.Metrics;
        float cell = Math.Max(0.01f, unit.Descent - unit.Ascent);
        // (TranslationScale: the reader's size for a translation's letters, 1 the cell's)
        font.Size = Math.Max(1, f.Ascent + f.Descent) / cell * m_translationScale;
        f.LatinBold = FakeBold(font, style);
        return f.Latin = font;
    }

    /// <summary>
    /// A translation's character in the Latin font of <paramref name="f"/>, or in a face that has it
    /// (a symbol as ♥ Roboto lacks: GDI's font linking finds one on Windows); Owned: a font made for it.
    /// </summary>
    private (SKFont Font, ushort Glyph, bool Owned) LatinGlyph(Font f, int rune)
    {
        var latin = Latin(f);
        ushort glyph = latin.GetGlyph(rune);
        if (glyph != 0 || rune < 0x10000 && char.IsWhiteSpace((char)rune))
            return (latin, glyph, false);
        // The game's own (Japanese) face first, then those the system finds for symbols, Japanese,
        // any; only a face that has the character as an outline: Android finds ♥ in its colour
        // emoji first, which draws nothing here, and has it only in a second "Noto Sans Symbols"
        // file (its fonts.xml's und-Zsym)
        if (!m_latinFallbacks.TryGetValue(rune, out var other))
        {
            var manager = SKFontManager.Default;
            var tried = new[] { f.Skia.Typeface }
                .Concat(new[] { "und-Zsym", "ja", null }.Select(l => manager.MatchCharacter(null, f.Style, l == null ? null : [l], rune)));
            m_latinFallbacks[rune] = other = tried.FirstOrDefault(t => HasOutline(t, rune)) ?? SystemFontWith(rune);
        }
        if (other != null)
            return (new SKFont(other, latin.Size) { Edging = latin.Edging, Subpixel = false, Hinting = latin.Hinting }, other.GetGlyph(rune), true);
        return (latin, glyph, false);
    }

    // The folders of the system's font files (Android, Linux), for a character no face found has
    private static readonly string[] s_fontFolders = ["/system/fonts", "/usr/share/fonts", "/usr/local/share/fonts"];
    private List<string>? m_fontFiles;

    /// <summary>
    /// A face of the system's font files that draws the character, when the font manager offers
    /// none (each file read once, on the first character missing; the faces kept).
    /// </summary>
    private SKTypeface? SystemFontWith(int rune)
    {
        m_fontFiles ??= s_fontFolders.Where(Directory.Exists)
            .SelectMany(d => Directory.EnumerateFiles(d, "*", SearchOption.AllDirectories))
            .Where(f => Path.GetExtension(f).ToLowerInvariant() is ".ttf" or ".otf" or ".ttc")
            .Order(StringComparer.Ordinal).ToList();
        foreach (string file in m_fontFiles)
            for (int index = 0; index < 16; index++)
            {
                var face = SKTypeface.FromFile(file, index);
                if (face == null)
                    break;
                if (HasOutline(face, rune))
                    return face;
                face.Dispose();
            }
        return null;
    }

    /// <summary>The face draws the character as an outline (not missing, not a colour bitmap).</summary>
    private static bool HasOutline(SKTypeface? face, int rune)
    {
        if (face == null || face.GetGlyph(rune) is not (> 0 and var glyph))
            return false;
        using var font = new SKFont(face, 32);
        using var path = font.GetGlyphPath(glyph);
        return path != null && !path.Bounds.IsEmpty;
    }

    public SkiaFonts()
    {
        // SYSTEM_FONT, the font of a new device context: about 16 pixels high, bold
        m_system = Make(new ScnFontRequest(16, 0, 0, 0, 700, 0, 0, 0, 0x80, 0, 0, "System"));
    }

    public int CreateFont(in ScnFontRequest request)
    {
        int id = m_next++;
        m_fonts[id] = Make(request);
        return id;
    }

    public int AddMemoryFonts(ReadOnlySpan<byte> file)
    {
        // Each face of the file (a collection has several)
        using var data = SKData.CreateCopy(file);
        int added = 0;
        for (int index = 0; index < 64; index++)
        {
            if (SKTypeface.FromData(data, index) is not { } face)
                break;
            m_memoryFaces.Add(face);
            m_memoryFamilies.Add(FamilyNames(face));
            added++;
        }
        if (added > 0)
            m_faces.Clear();
        return added;
    }

    public void DeleteFont(int font)
    {
        if (m_fonts.Remove(font, out var f))
        {
            f.Skia.Dispose();
            f.Latin?.Dispose();
        }
    }

    private Font Get(int font) => font != 0 && m_fonts.TryGetValue(font, out var f) ? f : m_system;

    private Font Make(in ScnFontRequest r)
    {
        // GDI's weights: a family is its regular and bold faces (the light ones are families of their
        // own names), so below 600 the regular face is drawn, from 600 on the bold one (made when the
        // family has none). Bitch Gakuen asks for 100: GDI draws it regular, and Android's Roboto,
        // one face of every weight, drew it thin
        var style = new SKFontStyle(r.Weight >= 600 ? 700 : 400, (int)SKFontStyleWidth.Normal,
            r.Italic != 0 ? SKFontStyleSlant.Italic : SKFontStyleSlant.Upright);
        var (face, standIn) = Face(r.Face, style);
        var font = new SKFont(face, 1) { Edging = SKFontEdging.Antialias, Subpixel = false, Hinting = SKFontHinting.Normal };
        // Height: > 0 the cell (ascent + descent), < 0 the em, 0 the default
        if (standIn)
        {
            // Measured as MS Gothic: its cell is its em
            float em = r.Height > 0 ? r.Height : r.Height < 0 ? -r.Height : 16;
            font.Size = em;
            if (r.Width > 0)
                font.ScaleX = r.Width / (em * StandInAverageWidth);
            int ascent = (int)Math.Round(em * StandInAscent), cellHeight = (int)Math.Round(em);
            return new Font(font, ascent, cellHeight - ascent, style);
        }
        var unit = font.Metrics;
        float cell = Math.Max(0.01f, unit.Descent - unit.Ascent);
        font.Size = r.Height > 0 ? r.Height / cell : r.Height < 0 ? -r.Height : 16;
        if (r.Width > 0 && font.Metrics.AverageCharacterWidth > 0)
            font.ScaleX = r.Width / font.Metrics.AverageCharacterWidth;
        var m = font.Metrics;
        return new Font(font, (int)Math.Round(-m.Ascent), (int)Math.Round(m.Descent), style);
    }

    /// <summary>
    /// Every family name of a face: Skia's (the typographic family, name 16, when there is one) and
    /// those of its name table - the family (name 1, the one GDI's CreateFont looks for) and the
    /// typographic family in each language. Nukitashi 2's Rounded-X Mgen+ 1m has "Rounded-X Mgen+ 1m
    /// regular" as its family and "Rounded-X Mgen+ 1m" as its typographic one, and its scripts ask
    /// for the former.
    /// </summary>
    private static string[] FamilyNames(SKTypeface face)
    {
        var names = new List<string> { face.FamilyName };
        const uint NameTag = 0x6E616D65;    // 'name'
        if (face.TryGetTableData(NameTag, out byte[]? table) && table is { Length: >= 6 })
        {
            int Word(int at) => at + 1 < table.Length ? table[at] << 8 | table[at + 1] : 0;
            int count = Word(2), strings = Word(4);
            for (int k = 0; k < count && 6 + 12 * k + 12 <= table.Length; k++)
            {
                int record = 6 + 12 * k;
                int platform = Word(record), encoding = Word(record + 2), id = Word(record + 6);
                int length = Word(record + 8), offset = strings + Word(record + 10);
                if ((id != 1 && id != 16) || offset + length > table.Length)
                    continue;
                if (platform is 0 or 3)
                    names.Add(System.Text.Encoding.BigEndianUnicode.GetString(table, offset, length & ~1));
                else if (platform == 1 && encoding == 0)
                    names.Add(new string(table.AsSpan(offset, length).ToArray().Where(b => b < 0x80).Select(b => (char)b).ToArray()));
            }
        }
        return names.Where(n => n.Length > 0).Distinct().ToArray();
    }

    /// <summary>The face asked for, or a stand-in for it (then measured as MS Gothic).</summary>
    private (SKTypeface Face, bool StandIn) Face(string name, SKFontStyle style)
    {
        string key = $"{name}/{style.Weight}/{style.Slant}";
        if (m_faces.TryGetValue(key, out var known))
            return known;
        // A face the scripts added (by any of its family names), the closest to the weight and slant asked for
        string wanted = name.Trim();
        if (m_memoryFaces.Where((f, k) => m_memoryFamilies[k].Any(n => n.Equals(wanted, StringComparison.OrdinalIgnoreCase)))
                .OrderBy(f => Math.Abs(f.FontStyle.Weight - style.Weight) + (f.FontStyle.Slant == style.Slant ? 0 : 1000))
                .FirstOrDefault() is { } added)
            return m_faces[key] = (added, false);
        var manager = SKFontManager.Default;
        // MS Gothic and MS Mincho themselves are measured by their own metrics, which are these
        if (Matching(manager, name, style) is { } own && !IsMsFace(name))
            return m_faces[key] = (own, false);
        bool serif = name.Contains("明朝") || name.Contains("Mincho", StringComparison.OrdinalIgnoreCase);
        string[] faces = m_codePage switch { 950 => s_hant, 936 => s_hans, _ => serif ? s_mincho : s_gothic };
        var face = faces.Concat(s_gothic).Select(n => Matching(manager, n, style)).FirstOrDefault(f => f != null)
            ?? manager.MatchCharacter(null, style, [TextLanguage], m_codePage == 932 ? 'あ' : '中')
            ?? SKTypeface.Default;
        return m_faces[key] = (face, true);
    }

    private static bool IsMsFace(string name) =>
        name.Replace('Ｍ', 'M').Replace('Ｓ', 'S').Replace('　', ' ').Trim() is "MS ゴシック" or "MS 明朝" or "MS Gothic" or "MS Mincho";

    /// <summary>The face of that family name, if the system has it (not a stand-in for it).</summary>
    private static SKTypeface? Matching(SKFontManager manager, string name, SKFontStyle style)
    {
        if (string.IsNullOrWhiteSpace(name))
            return null;
        var face = manager.MatchFamily(name, style);
        return face != null && face.FamilyName.Equals(name, StringComparison.OrdinalIgnoreCase) ? face : null;
    }

    /// <summary>A face for a character the font lacks.</summary>
    private SKTypeface? FallbackFor(int ch, SKFontStyle style)
    {
        if (!m_fallbacks.TryGetValue(ch, out var face))
            m_fallbacks[ch] = face = SKFontManager.Default.MatchCharacter(null, style, [TextLanguage], ch);
        return face;
    }

    private string Decode(int code)
    {
        byte[] bytes = code > 0xFF ? [(byte)(code >> 8), (byte)code] : [(byte)code];
        return m_text.GetString(bytes);
    }

    /// <summary>The font to draw a character with, and its glyph: the font's own, or a fallback's.</summary>
    private (SKFont Font, ushort Glyph, bool Owned) GlyphFor(Font f, string s)
    {
        int ch = s.Length > 0 ? char.ConvertToUtf32(s, 0) : '?';
        ushort glyph = f.Skia.GetGlyph(ch);
        if (glyph != 0 || char.IsWhiteSpace((char)ch))
            return (f.Skia, glyph, false);
        if (FallbackFor(ch, f.Skia.Typeface.FontStyle) is { } other)
        {
            var font = new SKFont(other, f.Skia.Size, f.Skia.ScaleX) { Edging = f.Skia.Edging, Subpixel = false, Hinting = f.Skia.Hinting };
            ushort g = font.GetGlyph(ch);
            if (g != 0)
                return (font, g, true);
            font.Dispose();
        }
        return (f.Skia, glyph, false);
    }

    public (int Width, int Height) TextExtent(int font, ReadOnlySpan<byte> text)
    {
        var f = Get(font);
        string s = ScnGaiji.Decode(m_text, text, Letters, out var gaiji);
        int width = 0;
        for (int i = 0; i < s.Length; i += char.IsSurrogatePair(s, i) ? 2 : 1)
        {
            if (gaiji != null && gaiji[i])
            {
                var (latin, letter, ownedLatin) = LatinGlyph(f, char.ConvertToUtf32(s, i));
                width += LatinAdvance(latin, letter, FakeBold(latin, f.Style));
                if (ownedLatin)
                    latin.Dispose();
                continue;
            }
            var (skia, glyph, owned) = GlyphFor(f, s.Substring(i, char.IsSurrogatePair(s, i) ? 2 : 1));
            width += Advance(skia, glyph);
            if (owned)
                skia.Dispose();
        }
        return (width, f.Ascent + f.Descent);
    }

    // GDI advances are whole pixels
    private static int Advance(SKFont font, ushort glyph) => (int)Math.Round(font.GetGlyphWidths([glyph])[0]);

    // A translation's letter made bold is that much wider, as a bold face's are (the Japanese
    // advances stay MS Gothic's, which the games lay out by)
    private static int LatinAdvance(SKFont font, ushort glyph, float bold) => (int)Math.Round(font.GetGlyphWidths([glyph])[0] + bold);

    public int Ascent(int font) => Get(font).Ascent;

    public ScnGlyph Glyph(int font, int code)
    {
        var f = Get(font);
        if (f.Glyphs.TryGetValue(code, out var cached))
            return cached;
        if (Letters != null && Letters.TryGetValue(code, out var text))
        {
            // a translation's letters (none, one or two) with the Latin font
            var letters = new List<ScnGlyph>();
            foreach (var rune in text.EnumerateRunes())
            {
                var (latin, letter, ownedLatin) = LatinGlyph(f, rune.Value);
                float bold = FakeBold(latin, f.Style);
                letters.Add(Render(latin, letter, bold, LatinAdvance(latin, letter, bold)));
                if (ownedLatin)
                    latin.Dispose();
            }
            return f.Glyphs[code] = letters.Count == 1 ? letters[0] : ScnGlyph.Compose(letters);
        }
        var (skia, glyph, owned) = GlyphFor(f, Decode(code));
        try
        {
            return f.Glyphs[code] = Render(skia, glyph, owned ? FakeBold(skia, f.Style) : f.Bold);
        }
        finally
        {
            if (owned)
                skia.Dispose();
        }
    }

    /// <summary>A glyph's coverage; <paramref name="bold"/>: its outline stroked that wide as well (FakeBold).</summary>
    private static ScnGlyph Render(SKFont font, ushort glyph, float bold = 0, int? advanceAs = null)
    {
        short advance = (short)(advanceAs ?? Advance(font, glyph));
        using var path = font.GetGlyphPath(glyph);
        var bounds = path?.Bounds ?? SKRect.Empty;
        if (path == null || bounds.IsEmpty)
            return new ScnGlyph(1, 1, 0, 0, advance, 0, 4, new byte[4]);     // a blank glyph: GDI's 1 x 1 box
        if (bold > 0)
            bounds.Inflate(bold / 2 + 1, bold / 2 + 1);
        int left = (int)Math.Floor(bounds.Left), top = (int)Math.Floor(bounds.Top);
        int width = (int)Math.Ceiling(bounds.Right) - left, height = (int)Math.Ceiling(bounds.Bottom) - top;
        using var bitmap = new SKBitmap(new SKImageInfo(width, height, SKColorType.Alpha8, SKAlphaType.Premul));
        using (var canvas = new SKCanvas(bitmap))
        using (var paint = new SKPaint { IsAntialias = true, Color = SKColors.White,
                                         Style = bold > 0 ? SKPaintStyle.StrokeAndFill : SKPaintStyle.Fill, StrokeWidth = bold })
        {
            canvas.Clear(SKColors.Transparent);
            canvas.Translate(-left, -top);
            canvas.DrawPath(path, paint);
        }
        // The black box: the rows and columns with ink
        var alpha = bitmap.GetPixelSpan();
        int stride = bitmap.RowBytes;
        int x0 = width, x1 = -1, y0 = height, y1 = -1;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
                if (alpha[y * stride + x] != 0)
                {
                    x0 = Math.Min(x0, x);
                    x1 = Math.Max(x1, x);
                    y0 = Math.Min(y0, y);
                    y1 = Math.Max(y1, y);
                }
        if (x1 < 0)
            return new ScnGlyph(1, 1, 0, 0, advance, 0, 4, new byte[4]);
        int boxX = x1 - x0 + 1, boxY = y1 - y0 + 1, pitch = (boxX + 3) & ~3;
        var bits = new byte[pitch * boxY];
        for (int y = 0; y < boxY; y++)
            for (int x = 0; x < boxX; x++)
                bits[y * pitch + x] = (byte)((alpha[(y0 + y) * stride + x0 + x] * 64 + 127) / 255);
        // Origin: the box's left from the pen, its top above the baseline
        return new ScnGlyph(boxX, boxY, left + x0, -(top + y0), advance, 0, pitch, bits);
    }

    public IReadOnlyList<byte[]> FixedPitchJapaneseFaces()
    {
        var faces = new List<byte[]>();
        foreach (string family in SKFontManager.Default.FontFamilies.Distinct().Order())
        {
            using var face = SKFontManager.Default.MatchFamily(family);
            if (face == null || !face.IsFixedPitch || face.GetGlyph('あ') == 0 || family.StartsWith('@'))
                continue;
            var bytes = Encodings.cp932.GetBytes(family);
            faces.Add(bytes.Length > 31 ? bytes[..31] : bytes);
        }
        // Linux and Android Japanese monospace fonts (Noto Sans Mono CJK JP...) are dual-width and
        // report IsFixedPitch == false; games like Signalist Stars!! loop forever when 006F returns
        // an empty list, so fall back to the face Face() maps to a Japanese stand-in
        if (faces.Count == 0)
            faces.Add(Encodings.cp932.GetBytes("ＭＳ ゴシック"));
        return faces;
    }

    public void Dispose()
    {
        foreach (var f in m_fonts.Values.Append(m_system))
        {
            f.Skia.Dispose();
            f.Latin?.Dispose();
        }
        m_fonts.Clear();
        foreach (var face in m_memoryFaces)
            face.Dispose();
        m_memoryFaces.Clear();
        m_memoryFamilies.Clear();
    }
}
