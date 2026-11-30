// C# versions of the smaller embedded x86 routines: copies, strings, tables, checksums, and the
// pixel loops that are not zooms or blends (sepia, thumbnails, a same-size zoom). Each is found
// by the signature of the whole routine (X86Routine.Signature, one per build) like the kernels of
// ScnVm.NativeKernels.cs and gives the bytes the x86 code gives; cases it does not take (blocks
// that overlap in a way the result depends on, counts the x86 code would wrap round to 4
// billion) run as x86 code (RunX86). The builds differ by engine version (v2.47's routines end
// with "ret 4", v2.49's and v2.50's with "ret"); the offsets named are in the START.SCN of a game
// of that version (Oreimo Plus, Sena Plus, Re: Rem Plus) unless said otherwise. Left out: the SSE2
// build of the zoom in those versions, which never runs: their scripts take the MMX paths, as
// the CPU the interpreter reports has no SSE.

using System.Buffers;
using System.Buffers.Binary;
using System.Numerics;
using System.Runtime.Intrinsics;

namespace OpenShiina.Scripting;

public sealed partial class ScnVm
{
    /// <summary>Two blocks of memory share no byte.</summary>
    private static bool Apart(long a, long aLength, long b, long bLength) => a + aLength <= b || b + bLength <= a;

    /// <summary>The bytes rows of rowBytes at start + k * stride (k below rows) lie in.</summary>
    private static (long Start, long Length) RowsSpan(int start, int stride, int rows, long rowBytes)
    {
        long first = start, last = start + (long)stride * (rows - 1);
        long low = Math.Min(first, last);
        return (low, Math.Max(first, last) + rowBytes - low);
    }

    private static bool Apart((long Start, long Length) a, (long Start, long Length) b) => Apart(a.Start, a.Length, b.Start, b.Length);

    private void SetL(ScnNativeArgs args, int index, int value) => Write32(args.Stack + 4 * index, value);

    private void RegisterNativeRoutines()
    {
        // Aneiro START 88717: a lone "ret" (the routine after it starts at 88718), called after
        // each file the scripts load themselves (0154 / 0156): a step this build leaves empty; and
        // Yakata Jukujo's START 284E9 (v2.37), a lone "ret 4" its title calls
        RegisterNative(["381CEBC19F264AFD8F65390B065E73D7B30254FC", "C49DE09449A81731B285F35FC93040BE5AF17321"], "ret", (vm, c, a) => { });

        // START 75A84 / 75EE4 / 85384: the CPU's features (CPUID: 1 Intel, 2 AMD, 10h MMX, 20h SSE,
        // 40h SSE2, 80h SSE3...) into l[0] and into the dword before the routine (gCPUID). The
        // CPU the interpreter reports (X86Cpu.Cpuid: an Intel with MMX, no SSE) gives 0x11, so
        // START takes its routines without SSE2 (Re: Rem Plus's own SSE2 zoom too). A START that
        // will not run without SSE2 (Bitch Nee-chan's "SSE2 をサポートしていません", Sorcery
        // Jokers' "CPU does not supported to SSE2"; "ＣＰＵが《ＳＳＥ２》に対応していません" is a
        // game's that none of the games here has, found by the retrom-project fork) is told SSE
        // and SSE2 as well (0x71). Tenki Ane 66724 and Ryoumaden 679C4: the same, the dword before it
        // reached by an add instead of a displacement
        RegisterNative(["B6FF80115E4E2727617C10E780653984637EDB0D", "9C94055F3764EB20CCEA440A6A01BE9363DBC93F",
                        "7D1E7B64EF418410F6DABE10BF9F76C14E607314"], "cpuid", (vm, c, a) =>
        {
            var code = vm.ReadBytes(c.CodeBase, c.CodeSize).AsSpan();
            int features = code.IndexOf(Encodings.cp932.GetBytes("SSE2 をサポートしていません")) >= 0
                           || code.IndexOf(Encodings.cp932.GetBytes("ＣＰＵが《ＳＳＥ２》に対応していません")) >= 0
                           || code.IndexOf("does not supported to SSE2"u8) >= 0 ? 0x71 : 0x11;
            // The interpreter's CPUID has no SSE: nothing to verify the SSE2 answer with
            using var verify = features == 0x11 ? vm.VerifyRegions(c, a, (a.Stack, 4), (vm.m_nativeTarget - 4, 4)) : null;
            vm.SetL(a, 0, features);
            vm.Write32(vm.m_nativeTarget - 4, features);
        });

        // START 75B51 / 75FAF: the save thumbnail, 100 x 75 from an 800 x 600 BGR picture: each
        // byte the average of an 8 x 8 block. Ero-On! 5D7A0: 16 x 12 from blocks of 50 x 50.
        // l[0] dst (bytes in a row), l[4] src (rows of 2400 bytes)
        RegisterNative(["DCEE38C4FB3BC259CFB217ABD2D2F712B23BB57A", "1444F8C617F489497F12A55553446AC99F217C14"], "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 8, 100, 75));
        RegisterNative("1174F52A9A080EAEF9B086E491846FF3D5B35EB8", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 50, 16, 12));
        // Can Fes! START 71211: 68 x 51 from blocks of 11 x 11 (the rest of the 800 x 600 picture left out)
        RegisterNative("4D0B738FCFB0B45B214E4DFE0C8F5F46129F0B09", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 11, 68, 51));
        // Ren'ai Saimin START 865B1 (v2.47): 84 x 63 from blocks of 9 x 9 (the rest left out too);
        // Saimin Seikatsu START 72760: 76 x 56 from blocks of 10 x 10
        RegisterNative("B51FD501F22CF51D019EF26160C1C35D6154CB2C", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 9, 84, 63));
        RegisterNative("13CE585B31BB34E5FA674268BD852030B126B3E6", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 10, 76, 56));
        // Nagagutsu wo Haita Deco START 10859F (v2.39): 160 x 120 from blocks of 5 x 5, the picture's rows
        // l[5] apart; 108617: the same 160 x 120 filled with BGR 75 BD CF, and 93 x 120 from blocks of
        // 6 x 6 into it 33 pixels in (rows of 480 bytes)
        RegisterNative("6C5DED8762FBFE6821145A7D410130EFDB95F93A", "thumbnail", (vm, c, a) =>
            vm.Thumbnail(c, a, 5, 160, 120, vm.NativeArg(a, 0), vm.NativeArg(a, 4), vm.NativeArg(a, 5)));
        RegisterNative("C80A13141C4B8840B831AAAEA03BC1F2674F128D", "thumbnail framed", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0);
            if (!vm.IsContiguous(dst, 160 * 120 * 3))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, 160 * 120 * 3);
            var fill = vm.Bytes(dst, 160 * 120 * 3);
            for (int k = 0; k < fill.Length; k += 3)
            {
                fill[k] = 0x75;
                fill[k + 1] = 0xBD;
                fill[k + 2] = 0xCF;
            }
            vm.Thumbnail(c, a, 6, 93, 120, dst + 99, vm.NativeArg(a, 4), vm.NativeArg(a, 5), 480);
        });
        // Mikoko START 589C0 (v2.46): 112 x 84 from blocks of 7 x 7
        RegisterNative("21C52517559904465696F7F765B049476EDE17BB", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 7, 112, 84));
        // Imouto Smile START 6D500: 80 x 60 from blocks of 10 x 10 (Kateinai Choukyou 2DE91, v2.31:
        // the same with the old engine's way into the routine)
        RegisterNative(["98EF46C517E4F797E130C2D3003A186ACE788B2F", "44620AFA82F065FFCECAB61D7549DFB59A7AAB00"], "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 10, 80, 60));
        // Imouto Smile's code with other numbers: Stellula Eques START 2E006 108 x 81 from blocks of
        // 7 x 7; Tsui☆Teru 2CB9A 88 x 66 from blocks of 9 x 9; Megane Choukyou 70C7F 136 x 102 from
        // blocks of 5 x 5; Toriko no Chigiri 77D0F 120 x 90 from blocks of 8 x 8 of a picture 1024
        // wide; both Majikan (7A8BF, 7EB0F) 160 x 90 from blocks of 8 x 8 of one 1280 wide
        RegisterNative("D66C2F764B8D01328BEA19F4CC79C00982DE0486", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 7, 108, 81));
        RegisterNative("6194AF08227EE7563AB58EB6CE826BA5701B58BA", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 9, 88, 66));
        RegisterNative("5078CB31E6D32F49FD938CC42388FF33D1EBFCFF", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 5, 136, 102));
        RegisterNative("AA715CB42FE7F7AA404D60F6712DEEF3C90541F4", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 8, 120, 90, 3072));
        RegisterNative("0966DA7EF10A6BED14AAF22522DDD4473774775F", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 8, 160, 90, 3840));
        // Baby, BE START 1BF35 and Itsuka, Dokoka de 21674 (Kateinai Choukyou's code with other numbers):
        // 64 x 48 from blocks of 12 x 12, from 12 rows and 16 pixels into the picture
        RegisterNative("872B9F46D054587EAFEB285FA85C83A80086485B", "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 12, 64, 48, vm.NativeArg(a, 0), vm.NativeArg(a, 4) + 0x70B0));
        // Shojo Mama START 6DF9F (v2.49; Miko Dashi's 63DD0, v2.47, "ret 4"): 104 x 78 from blocks
        // of 7 x 7; Bloody Rondo START A224F (v2.48): 244 x 183 from blocks of 3 x 3
        RegisterNative(["406D794CB83B2D60453AF6F8308F363D17998154", "E911B635E098CED69A383DEBA48A1FED4FFDA179"], "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 7, 104, 78));
        RegisterNative("B989AD7F42B182825C37945A4E8FDB2D4805E5F9", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 3, 244, 183));
        // Cleavage START 2901E (v2.33): 96 x 72 from blocks of 8 x 8, Azu Plus's code
        RegisterNative("EB31FA3CE0C4767074D322AC5A636A0B5C68D427", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 8, 96, 72));
        // The rows of those thumbnails from l[0] (one after the other) to l[1], 2,400 bytes apart:
        // Shojo Mama 6E233 (78 rows of 312 bytes; Miko Dashi 64143), Bloody Rondo A2581 (183 of 732)
        RegisterNative(["051CABA443EBCE28334111E6AF738B88F7FA7EB3", "C003D60A4E7F37520E7404C93B6592FCB4123B9A"], "rows 104 x 78", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 2400, vm.NativeArg(a, 0), 312, 78, 312));
        RegisterNative("6BA61D3CAF2525A790BFE440BE6267D30CD8BC65", "rows 244 x 183", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 2400, vm.NativeArg(a, 0), 732, 183, 732));
        // Cleavage 29313: 72 rows of 288 bytes
        RegisterNative("C4E2EF445D41ADB0A605D700A9FD74D4FD8C18F7", "rows 96 x 72", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 2400, vm.NativeArg(a, 0), 288, 72, 288));
        // Chou Saiminjutsu Gakuen's web trial START 8B3BF (v2.49, 1024 x 576, "ret"): Cleavage's code
        // for 128 x 72 from blocks of 8 x 8, rows of 3,072 bytes; 8B653: those 72 rows of 384 bytes
        // into a picture of 1024 x 576
        RegisterNative("C2CDA8C5B41C97EA6C4184D8C8EE08126DF6D3F7", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 8, 128, 72, 3072));
        RegisterNative("3019CA5FA1E524962E1B3635A4543A9F0174646C", "rows 128 x 72", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 3072, vm.NativeArg(a, 0), 384, 72, 384));
        // Doushite Daite Kurenai no!? START 8822F: 232 x 174 from blocks of 3 x 3 (the rest left out)
        RegisterNative("EFC1A7C2555C74261AD0BADB864569B4BF210B9D", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 3, 232, 174));
        // Chuuchuu Nurse START 70036AF3 / 70036B67 (v2.45): 160 x 120 from blocks of 5 x 5, and the
        // same code with blocks of 2 x 2 for 400 x 300
        RegisterNative("42515BD6BA1FCC24A41CA6A734692CC90E6577DB", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 5, 160, 120));
        RegisterNative("2853439284672B39391C2DEA48F204032D81382A", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 2, 400, 300));
        // Gensou no Idea START A3F6F (v2.49, 1280 x 720): 192 x 108 from blocks of 6 x 6, rows of 3,840 bytes
        RegisterNative("A358C4BDF44489F7DFB8A57F3BF7D3B7E63A31FF", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 6, 192, 108, 3840));
        // Gensou no Idea F5440 (The Pillagers of Raillore EFCLIB 3568, Chiccha na Hanayome EFCLIB
        // 2C29, other padding): l[3] dwords from l[4] to l[0], each XORed with the byte l[5] in
        // all four bytes (b | b << 8, then | << 16, as the x86 code builds it); a count under 1
        // runs as x86 code
        RegisterNative(["304020D68894542344EA2C8F8D67586EF480BE6F", "EC6DD9EC7E160D8BA47F26DB38B9A688C63951ED",
                        "1C6C23B7891138CF24BA9870804BA7213B69A774"], "xor dwords", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), count = vm.NativeArg(a, 3), src = vm.NativeArg(a, 4);
            uint key = (uint)vm.NativeArg(a, 5);
            key |= key << 8;
            key |= key << 16;
            if (count <= 0 || count > 0x4000000)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, count * 4);
            if (dst == src || Apart(dst, count * 4L, src, count * 4L))
            {
                // a dword is read before it is written: in place too
                byte[] bytes = vm.ReadBytes(src, count * 4);
                var words = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(bytes.AsSpan());
                for (int i = 0; i < words.Length; i++)
                    words[i] ^= key;
                vm.WriteBytes(dst, bytes);
            }
            else
                for (int i = 0; i < count; i++)
                    vm.Write32(dst + 4 * i, vm.Read32(src + 4 * i) ^ (int)key);
        });
        // Ao no Juuai 188BE (START2 18950; v2.34): the same 100 x 75 thumbnail, f[0] src, f[1] dst
        // (Boku Igai no Otoko o Shiranai Kanojo 58A3E, v2.49: "ret")
        RegisterNative(["FBBBFACF8D7BA58AC19D6E3581A07D1C7E6E96BB", "90D9CC3BB0ED87CFB81342B8E2A4EB00FDF1AB18"], "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 8, 100, 75, vm.Read32(a.F + 4), vm.Read32(a.F)));
        // Ran→Sem 6741B (v2.47): the same, its rows 2,400 bytes apart (in a picture of 800 x 600);
        // Boku Igai 58AB1 (v2.49: "ret")
        RegisterNative(["D9ABA7030C439C1EE095B165A3AE1098350BD572", "DDCBD9B3052D1E5DBBEE7D6C0400BCA5684C7B5C"], "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 8, 100, 75, vm.Read32(a.F + 4), vm.Read32(a.F), 2400, 2400));
        // Ayakashibito START2 12B77 (v2.34): 80 x 60 from blocks of 10 x 10, the same arguments
        RegisterNative("D9036751E14B2CD371970392C16FD29EB60CF5A8", "thumbnail",
                       (vm, c, a) => vm.Thumbnail(c, a, 10, 80, 60, vm.Read32(a.F + 4), vm.Read32(a.F)));

        // The Pillagers of Raillore START 3DAE54 / 3DAEA7 (SSE2): a 960 x 540 / 640 x 360 32-bit
        // picture enlarged two / three times into 1920 x 1080, each pixel repeated across and down.
        // l[0] dst, l[1] its stride, l[2] src, l[3] its stride
        RegisterNative("1A0CA904E74263F80CC1A2BBAC2E6AF86C1C838C", "enlarge x2", (vm, c, a) => vm.EnlargeWhole(c, a, 2, 960, 540));
        RegisterNative("F96B154D20F92ABAA59589044921B28E7DADBAE9", "enlarge x3", (vm, c, a) => vm.EnlargeWhole(c, a, 3, 640, 360));
        // Raillore 3DAFE3: 480 x 270 four times; 3D9DFC (MMX): 1280 x 720 into 1920 x 1080, each 2 x 2
        // pixels into 3 x 3 - the corners as they are, the edges' middles the averages of their
        // two, the middle the average of all four (Sorcery Jokers' movie 3:2 in 32 bits)
        RegisterNative("5D890BED7B136019B7D8848E93992501D2519721", "enlarge x4", (vm, c, a) => vm.EnlargeWhole(c, a, 4, 480, 270));
        RegisterNative("11726E4688DF316677B49171683930D9ED17D545", "enlarge 3:2", (vm, c, a) => vm.EnlargeThreeHalves(c, a, 640, 360));
        // Nukige Mitai na Shima ni Sunderu 1 and 2 (the same code; 2's START offsets): their
        // pictures made 1600 x 900. D4574 (SSE2): 800 x 450 twice; D4703: 400 x 225 four times;
        // D45C7: 532 x 300 three times and D3474 (MMX): 1066 x 600 by 3:2, whose next rows start
        // a little before the last ones' ends (1600 is not three times a whole number): each row
        // of three 16 bytes before the last's end, each pair of the picture's rows 2 bytes
        RegisterNative("4D34AEE67A84463DE527AA823BF6703BAFC5F16E", "enlarge x2", (vm, c, a) => vm.EnlargeWhole(c, a, 2, 800, 450));
        RegisterNative("EBAD70D00F39BA77E3B4272838E6A6DF725D5EE5", "enlarge x4", (vm, c, a) => vm.EnlargeWhole(c, a, 4, 400, 225));
        RegisterNative("45C0801C7C075557BECA31CE724D5A3899BA3671", "enlarge x3", (vm, c, a) => vm.EnlargeWhole(c, a, 3, 532, 300, 4, 16));
        RegisterNative("6E629A2EDD2C4A7A623FDAA306E08BCDDB859BE9", "enlarge 3:2", (vm, c, a) => vm.EnlargeThreeHalves(c, a, 533, 300, 2, 4));
        // Nukitashi's save thumbnail: CCA40, 233 x 131 made 32-bit (as Raillore's); D343C, its
        // mask, 44 x 44 of a picture 1600 wide; D3590, the frame of a 348 x 208 picture cleared
        // (ClearFrame); D3644, the first byte of each of its pixels times l[2], / 256 (l[0], rows
        // l[1] bytes apart)
        RegisterNative("2034E898B55E6D1D2BA78066F7C3EECB13900E83", "24 to 32 bits", (vm, c, a) => vm.To32Bits(c, a, 233, 131));
        RegisterNative("0CE30104B494F4C8DAC2285DDD309A45CA43381C", "mask44", (vm, c, a) => vm.Samples(c, a, 44, 4800));
        RegisterNative("37DC5CFF62785C36A6B9C66344AB58AAE8861E43", "clear frame", (vm, c, a) => vm.ClearFrame(c, a));
        RegisterNative("0DD98CFE48694D28F52A04E8BE4C8E5B2A312B50", "scale first bytes", (vm, c, a) =>
        {
            const int Width = 348, Height = 208;
            int dst = vm.NativeArg(a, 0), stride = vm.NativeArg(a, 1);
            uint factor = (uint)vm.NativeArg(a, 2);
            if (stride < Width * 4)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (Height - 1) * stride + Width * 4);
            for (int y = 0; y < Height; y++)
            {
                var row = vm.Bytes(dst + y * stride, Width * 4);
                for (int x = 0; x < Width * 4; x += 4)
                    row[x] = (byte)(row[x] * factor >> 8);
            }
        });
        // Raillore 3D243F: the 750 x 420 thumbnail of a 1920-pixel wide 24-bit picture, each byte the
        // average of 2 x 2; 3D24B7: 420 rows of 2,250 bytes from l[4] (rows 5,760 bytes apart) to
        // l[0] one after the other; 3D2765: the other way, from l[0] to l[1], rows l[2] bytes apart
        RegisterNative("A15FAA3A37D529AE5C73C12F7D5647E0F9DBF7ED", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 2, 750, 420, 5760));
        RegisterNative("EDC2AAF8FECE0B007FE9E8E6A84DB7491C835855", "rows 750 x 420", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 0), 2250, vm.NativeArg(a, 4), 5760, 420, 2250));
        RegisterNative("9AAFA46F7AE7F2DC37E76C780EDEC870012BB309", "rows 750 x 420", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), vm.NativeArg(a, 2), vm.NativeArg(a, 0), 2250, 420, 2250));
        // Raillore 3D27BC: 750 x 420 pixels of 24 bits at l[0] (one after the other) into 32 bits at
        // l[1] (rows l[2] bytes apart): FF, then the pixel's three bytes; Oni ga Kuru CD7A0: 238 x 133;
        // Doushite Daite Kurenai no!? 8855E: 232 x 174
        RegisterNative("BB68DCB924B8DB5AEF56E5452A05737BD1DF9BFA", "24 to 32 bits", (vm, c, a) => vm.To32Bits(c, a, 232, 174));
        RegisterNative("4E7AFE31B6653D60E34B305DB2A5E68023317F69", "24 to 32 bits", (vm, c, a) => vm.To32Bits(c, a, 750, 420));
        RegisterNative("62C3E0DAEA9FBD9D4945C17A3F12DBC00A96F7FA", "24 to 32 bits", (vm, c, a) => vm.To32Bits(c, a, 238, 133));
        // The save thumbnails of the 1280 x 720 games (24-bit pictures, rows of 3,840 bytes):
        // Shinigami no Testament START 8255F, 116 x 65 from blocks of 11 x 11; Tojita Sekai no Tori
        // Colony START 8824F, 240 x 135 from blocks of 5 x 5; Love & Piss START 82F2F, 232 x 130 from
        // blocks of 5 x 5. Arguments as Gensou no Idea's
        RegisterNative("F9C7EC158AD7FFF292E04686FA8D4254D94CEFF1", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 11, 116, 65, 3840));
        RegisterNative("75728C1CF427254DADD9B1E12944A9352FA74A7B", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 5, 240, 135, 3840));
        RegisterNative("5AFCED6431EF9C381EDAAE59D1055B5F3DE655F7", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 5, 232, 130, 3840));
        // Rows of a thumbnail from l[0] (one after the other) to l[1]: Testament 82648, 65 rows of 348
        // bytes, 3,840 apart; Tori Colony 884E3, 135 of 720, 3,840 apart, and 8852E, l[2] apart;
        // Kanojo ga Ore ni Kureta Mono 909A4, 84 rows of 450 bytes, 3,072 apart
        RegisterNative("703F2D11977DBC27CBAF7A16F1EC6D9A2212CB62", "rows", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 3840, vm.NativeArg(a, 0), 348, 65, 348));
        RegisterNative("21DFA52521953EAFA0CFA2FED49D420C0D21CF52", "rows", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 3840, vm.NativeArg(a, 0), 720, 135, 720));
        RegisterNative("E0E81F9785A0F274BCC8FD6AB2B644AF349B9ADC", "rows", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), vm.NativeArg(a, 2), vm.NativeArg(a, 0), 720, 135, 720));
        RegisterNative("1B4BCE0BEC3B4D1CD9E7C9606521224E6C26C6B4", "rows", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 3072, vm.NativeArg(a, 0), 450, 84, 450));
        // Gohoushi Nurse 86C14 and Lovecha 89924: 99 rows of 528 bytes, 3,840 apart
        RegisterNative("16F409F8E433571CD49C781CBDA5B49C512E8D1A", "rows", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), 3840, vm.NativeArg(a, 0), 528, 99, 528));
        // Testament 827CD: l[2] bytes from l[1] to l[0], each dword inverted - eight bytes a step when
        // l[3] is 0 (the bytes past the last eight left), else four. A count of 0 runs as x86 code
        RegisterNative("2E87AFFFFF1105B79D31E2277BFF3CB1DA38B2E8", "copy inverted", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1);
            uint bytes = (uint)vm.NativeArg(a, 2);
            long words = vm.NativeArg(a, 3) == 0 ? (bytes >> 3) * 2L : bytes >> 2;
            if (words == 0 || words > 0x4000000 || dst != src && !Apart(dst, words * 4, src, words * 4))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)words * 4);
            var data = vm.ReadBytes(src, (int)words * 4);
            for (int i = 0; i < data.Length; i++)
                data[i] = (byte)~data[i];
            vm.WriteBytes(dst, data);
        });
        // Kanojo ga Ore ni Kureta Mono 970DC: 22 x 22 bytes to l[1], each the first byte of a pixel
        // of the 24-bit picture at l[0] (rows of 3,072 bytes) * 64 / 255
        RegisterNative("697ECC2DF28991A03AF2B0849DD0BB1CFEC99854", "mask 22 x 22", (vm, c, a) =>
        {
            const int Side = 22, Stride = 3072;
            int src = vm.NativeArg(a, 0), dst = vm.NativeArg(a, 1);
            if (!Apart(dst, Side * Side, src, Stride * (Side - 1) + Side * 3))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, Side * Side);
            var output = new byte[Side * Side];
            var row = new byte[Side * 3];
            for (int y = 0; y < Side; y++)
            {
                vm.ReadBytes(src + y * Stride, row);
                for (int x = 0; x < Side; x++)
                    output[y * Side + x] = (byte)((row[3 * x] << 6) / 255);
            }
            vm.WriteBytes(dst, output);
        });
        // Hana to Otome ni Shukufuku o Royal Bouquet 4CAEC: 892,740 dwords at l[1] XORed with a key
        // from l[0], after each the key + 1, rotated left by 3, its bytes reversed; Tekoire
        // Princess! 2FEBC: 1,734,936 dwords; Imouto Smile 6D5EC: 1,317,920; Sadistic Little 5AE8C: 433,120;
        // Yokorenbo 2B5CF: 395,420; Manin Chijo Densha 2 295E1: 315,000; Niizuma to Yuukaihan 2D043:
        // 732,950; Onedari Onapet 4ED8C: 654,273; Gibo to Oba 29FAA: 292,360;
        // Classmate no Okaa-san 26330: 319,096
        RegisterNative("B4937B7F8A71BA951426F3E44AC8D0ED313E669A", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0xD9F44));
        RegisterNative("9598BC877F66A2208AD03940D710BD0620B464F4", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x1A7518));
        RegisterNative("A470F7A6AA684E2AF9F1EBF445D60C63C4269657", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x141C20));
        RegisterNative("6CDD92F21FABE3FBF5353F8D5A210AED96E9EF86", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x69BE0));
        RegisterNative("1EB7C3A5BABAEC65C179ACD912C8032A77D690BC", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x6089C));
        // Nagagutsu wo Haita Deco START 1086B5: 2,985,250 dwords
        RegisterNative("6D73D03AEC9CD8D6477AC066F39353EBD70D722E", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x2D8D22));
        // Mikoko START 58AAC: 1,035,840 dwords
        RegisterNative("5001DBCBDC99A57EE01BE17BA747BD536327C00A", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0xFCE40));
        // The games of 2026-11-11 (the same code with other numbers): xor streams of Oshikake!
        // Entremets 66D2D (465,148 dwords), Helter Skelter 2C7D1 (738,390), Mahou Shoujo no Taisetsu na
        // Koto 649AC (680,228), Tenki Ane 668DE and Ryoumaden 67B7E (444,384), Sensei! Shite Ageru
        // 818D7 (439,296, "ret"); thumbnails of Intruder 8C20F (228 x 171 from blocks of 3 x 3),
        // Kinpatsu Tarou Monogatari 85B0F (176 x 99 from 7 x 7, rows of 3,840 bytes), Mahou Shoujo
        // 648C0 (76 x 57 from 10 x 10), Onegan! 8038F (128 x 96 from 6 x 6); their blocks (Intruder
        // 8C4A3, Onegan! 806C1, Mahou Shoujo 64C33, 2400 apart; Kinpatsu 85DEE, Tenki Ane 66BB0 and
        // Ryoumaden 67E50, l[2] apart); Intruder 8C53E: 228 x 171 to 32 bits
        RegisterNative("D3F10A5331FAED973E0D5C4ADBC0C17AC61C85D8", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x718FC));
        RegisterNative("58F7EC0154230F9EE4D7824F55E494E5FC977CCD", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0xB4456));
        RegisterNative("5A0F18D1D20B4C9ADBD9C1FB5192362A4710377A", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0xA6124));
        RegisterNative("BDD786F14B5585729034ECF5BFA499AD594E9AF8", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x6C7E0));
        RegisterNative("2C78CF811E6E950792D2AA44E958A75DD65EBB93", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x6B400));
        RegisterNative("4C38545AC2151CB0A0C981EC41A7EEC62F895793", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x4CE78));
        RegisterNative("C54F6F14AF68AE34764F162415D5F0D324C8360F", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0xB2F16));
        RegisterNative("7E0BA6EEEB744EEAF69E579C4C45FF831568F2C6", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x9FBC1));
        RegisterNative("CAD72142EE78EF317432BBC20C929C2031BF0311", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x47608));
        RegisterNative("64696516F3693E1FEDD951127715230A195065B6", "xor stream", (vm, c, a) => vm.XorStream(c, a, 0x4DE78));
        RegisterNative("B92CFBBFE981CBC4DE6AB5295ED8BC95845A764D", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 3, 228, 171));
        RegisterNative("3921567C66959F8FBD5645C33784193E86699A85", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 7, 176, 99, 3840));
        RegisterNative("913817CA94DE3A84D624A9047C4F36FE533497E6", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 10, 76, 57));
        RegisterNative("86B517E8D48A7D8B821797BA9CDFE991A5FE1A30", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 6, 128, 96));
        RegisterNative("43862B03B539BDA7DBE46167C012CC16EE5201EE", "block", (vm, c, a) => vm.BlockCopy(c, a, 171, 684, 2400));
        RegisterNative("43DB3C7C5C48ECE26C893C11BC799DDD277F798E", "block", (vm, c, a) => vm.BlockCopy(c, a, 96, 384, 2400));
        RegisterNative("488E0AD30804471203F455834EE0B05BEBAD18F9", "block", (vm, c, a) => vm.BlockCopy(c, a, 57, 228, 2400));
        RegisterNative("ED1030CF4AA1E917815C2F5727CA53CCB0FC85A6", "block", (vm, c, a) => vm.BlockCopy(c, a, 99, 528, vm.NativeArg(a, 2)));
        RegisterNative("A494DC6C32A1CEC57CE2343846C1FEA3CC1BA360", "block", (vm, c, a) => vm.BlockCopy(c, a, 78, 312, vm.NativeArg(a, 2)));
        RegisterNative("1584AA75FAEC7B2EC1DF81043D8F455F30423D21", "24 to 32 bits", (vm, c, a) => vm.To32Bits(c, a, 228, 171));
        // Raillore EFCLIB 92F0 (Tojita Sekai no Tori Colony EFCLIB 666C, other padding): l[1] dwords at
        // l[0] inverted (XOR FFFFFFFF); a count under 1 runs as x86 code
        RegisterNative(["F79705977D2B17A02E3A733E04EF5BA87A031A92", "C4E79AD74DF00F25B64339C72CF808E9E7627276"], "invert dwords", (vm, c, a) =>
        {
            int at = vm.NativeArg(a, 0), count = vm.NativeArg(a, 1);
            if (count <= 0 || count > 0x4000000)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, at, count * 4);
            var bytes = vm.Bytes(at, count * 4);
            for (int i = 0; i < bytes.Length; i++)
                bytes[i] ^= 0xFF;
        });
        // Raillore 3D9CA7: the first byte of each pixel of 1920 x 1080 at l[0] times (the second
        // byte of l[1]'s pixel + 1), >> 8 (imul, then ah); both rows l[2] bytes apart
        RegisterNative("B830BE90B783CA51533E8B9E1E52F05F6CBCB9C5", "mask byte 0", (vm, c, a) =>
        {
            const int Width = 1920, Height = 1080, RowBytes = Width * 4;
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1), stride = vm.NativeArg(a, 2);
            var span = RowsSpan(dst, stride, Height, RowBytes);
            if (Math.Abs((long)stride) < RowBytes || dst != src && !Apart(span, RowsSpan(src, stride, Height, RowBytes)))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, (int)span.Start, (int)span.Length);
            // The rows in place: apart, or the same pixels (each reads its own second byte before
            // its first is written)
            for (int y = 0; y < Height; y++, dst += stride, src += stride)
                MaskByte0(System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(vm.Bytes(dst, RowBytes)),
                          System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(vm.Bytes(src, RowBytes)));
        });
        // Raillore 39A40C: the width of the string at l[0] - each byte's width from a table of 256,
        // "[" / "{" choosing l[1]'s / l[3]'s table, "]" / "}" l[2]'s again (the first one), a
        // Shift-JIS lead byte (81-9F, E0-FC) l[4] for its two bytes (the second one is not looked
        // at, a 0 there too); l[0] = the width, l[1] = the table in use at the end
        RegisterNative("6257404FB455FA61F6AEEC6B7E158251BF6C0B06", "text width", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 0), table = vm.NativeArg(a, 2), wide = vm.NativeArg(a, 4), width = 0;
            using var verify = vm.VerifyRegion(c, a, a.Stack, 8);
            for (int b; (b = vm.ReadByte(p)) != 0;)
            {
                switch (b)
                {
                    case 0x5B: table = vm.NativeArg(a, 1); p++; break;
                    case 0x5D or 0x7D: table = vm.NativeArg(a, 2); p++; break;
                    case 0x7B: table = vm.NativeArg(a, 3); p++; break;
                    case >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC: width += wide; p += 2; break;
                    default: width += vm.ReadByte(table + b); p++; break;
                }
            }
            vm.SetL(a, 0, width);
            vm.SetL(a, 1, table);
        });

        // Ao no Juuai 7F562 (START2 7F7B2; v2.34): l[0] = the index of the first word l[1] in the
        // string of words at l[0] (before its 0), else -1. Boku Igai 69231 (v2.49): "ret"
        RegisterNative(["974E8152ACDBC5F4413632178D75F40431C4A296", "D9C263218CAF74B4CC2C4D3B24E32216D31F01FC"], "wcsindex", (vm, c, a) =>
        {
            int start = vm.NativeArg(a, 0), result = -1;
            ushort ch = (ushort)vm.NativeArg(a, 1);
            using var verify = vm.VerifyRegion(c, a, a.Stack, 4);
            for (int p = start; ; p += 2)
            {
                ushort w = vm.Read16(p);
                if (w == 0)
                    break;
                if (w == ch)
                {
                    result = (int)((uint)(p - start) >> 1);
                    break;
                }
            }
            vm.SetL(a, 0, result);
        });

        // START 75E25 / 76273 (Ero-On! 5DA73): 600 rows of 2400 bytes from l[1] (one after the
        // other) to l[0], rows 2404 bytes apart; Vanquish START 05A48 (v2.33): 480 rows of 1920
        static void RowsApart(ScnVm vm, ScnContext c, ScnNativeArgs a, int rows, int bytes)
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1), stride = bytes + 4;
            var dstSpan = RowsSpan(dst, stride, rows, bytes);
            if (!Apart(dstSpan, (src, (long)rows * bytes)))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)dstSpan.Length);
            for (int y = 0; y < rows; y++)
                vm.MoveMemory(dst + y * stride, src + y * bytes, bytes);
        }
        RegisterNative(["F1057FFC43DC4027C0B8A90D039081D9AB4A4FF0", "87545B986579B5F66308666715D8D25592FF6D1D",
                        "8514C2A5241A1CFDC4981987E33A1E03B24861AC"], "rows600",
            (vm, c, a) => RowsApart(vm, c, a, 600, 2400));
        RegisterNative("E51CCAE189F93155F5E0562C60F9A57E317E5E36", "rows480", (vm, c, a) => RowsApart(vm, c, a, 480, 1920));

        // START 75EC3 / 76311: 75 rows of 300 bytes from l[0] (one after the other) to l[1], rows
        // 2400 bytes apart (a thumbnail into a picture); Ero-On! 5DB11: 12 rows of 48 bytes;
        // Re: Rem Plus 85674: 90 rows of 480 bytes, 3840 apart; Kuroneko Plus 7637C (and the v2.49
        // games after it, Sena 7635C): 75 rows of 300 bytes, l[2] apart
        RegisterNative(["EF78DA983F119F2B9CC9911836AC09DCBD855592", "674C88AE8D38EC510159CD09D1D58E75E64EABA9"], "block",
                       (vm, c, a) => vm.BlockCopy(c, a, 75, 300, 2400));
        RegisterNative("9721452713208958DEE71DA51F85540180359028", "block", (vm, c, a) => vm.BlockCopy(c, a, 12, 48, 2400));
        RegisterNative("C4839FCEF4CF13538D043A595B66E1D7B9B04E21", "block", (vm, c, a) => vm.BlockCopy(c, a, 90, 480, 3840));
        // (Pure Love! 59BB0 the same code ending in "ret 4")
        RegisterNative(["0D838E63CAFB1E7CC81D190CFCDE10611E8598BA", "B196C3BFA5281E1934E8752151BE07DFDE20AF69"], "block",
                       (vm, c, a) => vm.BlockCopy(c, a, 75, 300, vm.NativeArg(a, 2)));
        // You∽Gaku START 73740 (Kuroneko Plus's code, "ret 4"): 51 rows of 204 bytes, l[2] apart
        RegisterNative("55594B73A6BDA2852130E5763B8C69E06EC7BC9D", "block", (vm, c, a) => vm.BlockCopy(c, a, 51, 204, vm.NativeArg(a, 2)));
        // Iyashinbo's code with other numbers, rows 2400 bytes apart unless said (each a thumbnail
        // into its save picture):
        // Stellula Eques START 2E373: 81 rows of 324 bytes
        RegisterNative("4E7D6A0A1EDD1FD3B82FE588F4F371B81A827300", "block", (vm, c, a) => vm.BlockCopy(c, a, 81, 324, 2400));
        // Tsui☆Teru 2CE93: 66 rows of 264 bytes
        RegisterNative("B6F4305863648A5E2CC2901936ED6078BF8DBA08", "block", (vm, c, a) => vm.BlockCopy(c, a, 66, 264, 2400));
        // Megane Choukyou 70F13 ("ret"): 102 rows of 408 bytes
        RegisterNative("A9829E768957DE9E907D5A6B656861E447440BB8", "block", (vm, c, a) => vm.BlockCopy(c, a, 102, 408, 2400));
        // Draculius 2D4C3: 60 rows of 240 bytes
        RegisterNative("6C8C43BDDF962656DC28958EB629C68B790BD120", "block", (vm, c, a) => vm.BlockCopy(c, a, 60, 240, 2400));
        // Toriko no Chigiri 77FA3 ("ret"): 90 rows of 360 bytes, 3072 apart
        RegisterNative("5B0447E7704CAD39460875AE8F34A99177FBF2EF", "block", (vm, c, a) => vm.BlockCopy(c, a, 90, 360, 3072));
        // Imouto Smile START 6D8C0: 60 rows of 240 bytes, l[2] apart
        RegisterNative("BEEA1D31822C5C23C3EACC3DBE9424F89897724B", "block", (vm, c, a) => vm.BlockCopy(c, a, 60, 240, vm.NativeArg(a, 2)));
        // Chiccha na Hanayome B9224 / B9270: 75 rows of 396 bytes, 3840 apart / l[2] apart;
        // Doushite Daite Kurenai no!? 884C3: 174 rows of 696 bytes, 2400 apart (its thumbnail); Love &
        // Piss 831C3: 130 rows of 696 bytes, 3840 apart
        RegisterNative("D8A858C959C1C8906AF1F02A9BF4F2B2AC6940E4", "block", (vm, c, a) => vm.BlockCopy(c, a, 174, 696, 2400));
        RegisterNative("D9795CF83BFC96E0F066C4BFA6DF8DA484186E3D", "block", (vm, c, a) => vm.BlockCopy(c, a, 130, 696, 3840));
        RegisterNative("8477782400863E751B269B913DC8D4319F6F5BDF", "block", (vm, c, a) => vm.BlockCopy(c, a, 75, 396, 3840));
        RegisterNative("1253D6DD445B3CE501A06A6ED7C8F50CC32F44BF", "block", (vm, c, a) => vm.BlockCopy(c, a, 75, 396, vm.NativeArg(a, 2)));
        // Can Fes! START 71583: 51 rows of 204 bytes, 2400 apart (its 68 x 51 thumbnail into an
        // 800 x 600 picture)
        RegisterNative("1249F52FDF84986E2917C68EBA9DC210A93F1B1C", "block", (vm, c, a) => vm.BlockCopy(c, a, 51, 204, 2400));
        // Bitch Nee-chan C11C4: 128 rows of 684 bytes (0xAB dwords), 3840 apart; Bitch Gakuen
        // C3724: 128 rows of 681 bytes (0xAA dwords and a byte), 3840 apart (every frame of text)
        RegisterNative("796FFAA089B4BBA15CDDB190D35F8529B95949A7", "block", (vm, c, a) => vm.BlockCopy(c, a, 128, 684, 3840));
        RegisterNative("EC35C823FB602E8AA31C44D28AE1C1FD15808C7B", "block", (vm, c, a) => vm.BlockCopy(c, a, 128, 681, 3840));
        // Gensou no Idea START A424E: 108 rows of 576 bytes, l[2] apart; Ren'ai Saimin 86923: 63
        // rows of 252 bytes, 2400 apart; Saimin Seikatsu 72AD3: 56 rows of 228 bytes, 2400 apart
        RegisterNative("1A6A7DF7ED1D7E7ADA9CBD9D73D5BCD182FBD18A", "block", (vm, c, a) => vm.BlockCopy(c, a, 108, 576, vm.NativeArg(a, 2)));
        RegisterNative("D67830C1D9986B4B4F9D222727844E17DD9FA26F", "block", (vm, c, a) => vm.BlockCopy(c, a, 63, 252, 2400));
        RegisterNative("2B2980447A2FE263CC8F761EF89A62EEEAD146AA", "block", (vm, c, a) => vm.BlockCopy(c, a, 56, 228, 2400));
        // Nagagutsu wo Haita Deco START 108895: 600 rows of 2400 bytes from l[1] (l[2] apart) to l[0], 2404
        // apart; 108904: 768 rows of 1800 bytes, 1804 apart; 108974: its thumbnail's 120 rows of 480
        // bytes from l[0] to l[1], l[2] apart
        RegisterNative("898465C22E15FBF0D02AD2A6C5623B0AF255F563", "rows 800 x 600", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 0), 2404, vm.NativeArg(a, 1), vm.NativeArg(a, 2), 600, 2400));
        RegisterNative("9A0775F5654972C34D2357ABD82214859F14FEB0", "rows 600 x 768", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 0), 1804, vm.NativeArg(a, 1), vm.NativeArg(a, 2), 768, 1800));
        RegisterNative("DFE54F40674DA1E42091F040F59F6646A607BCB8", "rows 160 x 120", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), vm.NativeArg(a, 2), vm.NativeArg(a, 0), 480, 120, 480));
        // Mikoko START 58D33: its thumbnail's 84 rows of 336 bytes, 2400 apart
        RegisterNative("EF8538B90F657DAD13AEF88D5B0A5E96B381C00A", "block", (vm, c, a) => vm.BlockCopy(c, a, 84, 336, 2400));
        // Chuuchuu Nurse START 36E63: 120 rows of 480 bytes, 2400 apart; Chuuni Hime no Teikoku
        // B5CA0: 113 rows of 600 bytes, l[2] apart; Hin wa Bokura no Fuku no Kami 79483: 135 rows of
        // 540 bytes, 2400 apart (its thumbnail 791EF: 180 x 135 from blocks of 4 x 4)
        RegisterNative("CCB25767FDC61D58E6DF8CCFAF6F3DC307507A6E", "block", (vm, c, a) => vm.BlockCopy(c, a, 120, 480, 2400));
        RegisterNative("18B40ED593BA0D8694F9D9AC84B0447B111C1E90", "block", (vm, c, a) => vm.BlockCopy(c, a, 113, 600, vm.NativeArg(a, 2)));
        RegisterNative("1D24D30FA945DE31800DBFF3BD65302D927C5BF3", "block", (vm, c, a) => vm.BlockCopy(c, a, 135, 540, 2400));
        RegisterNative("785A46B3591A9D74328538693E78796F8A4FAA4E", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 4, 180, 135));
        // Ren'ai Saimin TOPMENU 1737E: 300 rows of 400 BGR pixels from l[1] (one after the other) to
        // l[0], rows 1204 bytes apart, each made grey: (B * 114478 + G * 586611 + R * 298912) /
        // 1000000 in its three bytes (a pixel at a time, as the x86 code reads and writes them)
        RegisterNative("700B6D61EFA1B749640268CFDD48907F02D7B86F", "grey 400x300", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1);
            using var verify = vm.VerifyRegion(c, a, dst, 299 * 1204 + 1200);
            for (int y = 0; y < 300; y++, dst += 4)
                for (int x = 0; x < 400; x++, src += 3, dst += 3)
                {
                    uint v = ((uint)vm.ReadByte(src) * 114478 + (uint)vm.ReadByte(src + 1) * 586611 + (uint)vm.ReadByte(src + 2) * 298912) / 1000000;
                    vm.WriteByte(dst, (byte)v);
                    vm.WriteByte(dst + 1, (byte)v);
                    vm.WriteByte(dst + 2, (byte)v);
                }
        });

        // Bitch Nee-chan C7C2C (Bitch Gakuen CA19C, Bitch Shimai C9D6C; once at the start): 25 x 25
        // samples of the first byte of 24-bit pixels from l[0] (rows 3840 bytes apart) to l[1],
        // each b * 64 / 255; read and written in the x86 code's order. Chiccha na Hanayome C04AC:
        // the same code with 26 x 26 (its row step 3840 - 26 * 3)
        RegisterNative("36FEBAB2B4673E7C14FF5B69625F879475C6F6AE", "samples25", (vm, c, a) => vm.Samples(c, a, 25));
        RegisterNative("06344B77ECB765B91AC2094D95D2976F0E228EE7", "samples26", (vm, c, a) => vm.Samples(c, a, 26));

        // Bitch Gakuen 2B8BC (Bitch Shimai 2B70C): strrchr for Shift-JIS text: l[0] = the
        // address of the last byte l[2] in the string at l[1], lead bytes 81-9F and E0-FC
        // taking their next byte with them (a 0 after a lead byte ends the string), else 0
        RegisterNative("B15B347864344219C0D7C41EFA26FB360D393ED8", "strrchr", (vm, c, a) =>
        {
            using var verify = vm.VerifyRegion(c, a, a.Stack, 4);
            int s = vm.NativeArg(a, 1), found = 0;
            byte ch = (byte)vm.NativeArg(a, 2);
            for (int b; s != 0 && (b = vm.ReadByte(s)) != 0; s++)
            {
                if (b is >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC)
                {
                    if (vm.ReadByte(++s) == 0)
                        break;
                }
                else if (b == ch)
                    found = s;
            }
            vm.SetL(a, 0, found);
        });

        // START 75F62 / 763AC / 85844: f[2] = the index of the first word f[0] in the string of
        // words at f[1] (before its 0), else -1
        RegisterNative(["625BEDD645CDC8948BCDADC78515BD3D979A5D1A", "D8162510516400B08E35C7772F9CDAACC826BE5C"], "wcsindex", (vm, c, a) =>
        {
            ushort ch = (ushort)vm.Read32(a.F);
            int start = vm.Read32(a.F + 4), result = -1;
            using var verify = vm.VerifyRegion(c, a, a.F + 8, 4);
            for (int p = start; ; p += 2)
            {
                ushort w = vm.Read16(p);
                if (w == 0)
                    break;
                if (w == ch)
                {
                    result = (int)((uint)(p - start) >> 1);
                    break;
                }
            }
            vm.Write32(a.F + 8, result);
        });

        // START 75FAB / 763F3 / 8588C: f[2] = the offset of the first byte f[0] in the string at
        // f[1] (before its 0), else -1
        RegisterNative(["1BA6C16D9E3B19F01F3582BE297FFA7A675F3603", "FC6BD4250CAC523AB50FF78AAA7D8E8EBDD925B4"], "strindex", (vm, c, a) =>
        {
            byte ch = (byte)vm.Read32(a.F);
            int start = vm.Read32(a.F + 4), result = -1;
            using var verify = vm.VerifyRegion(c, a, a.F + 8, 4);
            for (int p = start; ; p++)
            {
                byte b = vm.ReadByte(p);
                if (b == 0)
                    break;
                if (b == ch)
                {
                    result = p - start;
                    break;
                }
            }
            vm.Write32(a.F + 8, result);
        });

        // START 75FEE / 76434 / 858D0 (Ero-On! 5DC31, Aneiro 889E6, Miko Dashi 6421C): l[0] = NOT l[1], l[2] bytes, by 8 bytes
        // (l[3] = 0: the count rounded down to 8) or by 4
        RegisterNative(["8EE6D4D8C30D61F6379F0F7FA42BAB648AE0483E", "0CF868D5FF21E737808C7235BF0D164BFDE48B4F",
                        "516F6F4090493362A1590006FF9F3031DFFC9346", "039192F71200D43AF29A5F5AE0682CCAC4317F2C",
                        "7B2B7B77BACDED981FFB2FEBE08F68CBFB09DB09", "CD4D7E16634D0824BA915D35DFE8555BC0971D1B",
                        "F09D5672C0E378DB7DEAB4703FE65D4FB6983E76"], "not", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1);
            uint count = (uint)vm.NativeArg(a, 2);
            long bytes = vm.NativeArg(a, 3) == 0 ? (count >> 3) * 8L : (count >> 2) * 4L;
            if (bytes == 0 || bytes > 0x10000000 || dst != src && !Apart(dst, bytes, src, bytes))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)bytes);
            vm.MapDwords(dst, src, (int)bytes, v => ~v);
        });

        // START 7633C / 7678A / 85C1C (Ero-On! 5DC80): strnicmp of l[0] and l[1] (A-Z as a-z), at
        // most l[2] bytes; l[3] = the count left where they differ or one ends (0 = equal)
        RegisterNative(["2D36B031F4C93E1FD11A2474378A26F53A9CB62A", "DAB4F2DE807F4120AB0D07F77C7F4C686804200D"], "strnicmp", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 0), q = vm.NativeArg(a, 1);
            uint n = (uint)vm.NativeArg(a, 2);
            using var verify = vm.VerifyRegion(c, a, a.Stack + 12, 4);
            static byte Lower(byte b) => b is >= 0x41 and <= 0x5A ? (byte)(b | 0x20) : b;
            while (n != 0)
            {
                byte x = Lower(vm.ReadByte(p)), y = Lower(vm.ReadByte(q));
                if (x != y || --n == 0 || x == 0 || y == 0)
                    break;
                p++;
                q++;
            }
            vm.SetL(a, 3, (int)n);
        });

        // Niwaka Ane START 5DD3A (MMX): two pictures mixed into a third. l[0] dst, l[1] / l[2] the
        // two sources, l[3..5] their strides (dst, first, second), l[6] / l[7] the width (pixels) and
        // height, l[8] / l[9] the second's and the first's shares: each byte = (A * a + B * (257 - a))
        // >> 8 with a = l[9] * 257 / (l[8] + l[9]) (nothing when the sum or the size is 0). A pixel
        // whose first byte is 0 takes the other picture's three other bytes (its own first byte
        // kept), so a transparent pixel mixes as the other one's colour. Pictures that overlap other
        // than in place run as x86 code
        RegisterNative("9C8566BF089AE3AB9F1DE17F5F127B29EAE11E0D", "mix two", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), first = vm.NativeArg(a, 1), second = vm.NativeArg(a, 2);
            int dstStride = vm.NativeArg(a, 3), firstStride = vm.NativeArg(a, 4), secondStride = vm.NativeArg(a, 5);
            uint width = (uint)vm.NativeArg(a, 6), height = (uint)vm.NativeArg(a, 7);
            uint shareB = (uint)vm.NativeArg(a, 8), shareA = (uint)vm.NativeArg(a, 9);
            uint sum = shareA + shareB;
            if (width == 0 || height == 0 || sum == 0)
                return;
            if (width > 0x4000 || height > 0x4000)
            {
                vm.RunX86(c, a);
                return;
            }
            long rowBytes = width * 4L;
            var d = RowsSpan(dst, dstStride, (int)height, rowBytes);
            var f = RowsSpan(first, firstStride, (int)height, rowBytes);
            var s = RowsSpan(second, secondStride, (int)height, rowBytes);
            if (!(dst == first && dstStride == firstStride || Apart(d.Start, d.Length, f.Start, f.Length))
                || !(dst == second && dstStride == secondStride || Apart(d.Start, d.Length, s.Start, s.Length)))
            {
                vm.RunX86(c, a);
                return;
            }
            uint wa = (uint)((ulong)shareA * 257 / sum), wb = 257 - wa;
            using var verify = vm.VerifyRegion(c, a, (int)d.Start, (int)d.Length);
            var rowA = ArrayPool<byte>.Shared.Rent((int)rowBytes);
            var rowB = ArrayPool<byte>.Shared.Rent((int)rowBytes);
            for (uint y = 0; y < height; y++)
            {
                var pa = rowA.AsSpan(0, (int)rowBytes);
                var pb = rowB.AsSpan(0, (int)rowBytes);
                vm.ReadBytes(first + (int)(y * firstStride), pa);
                vm.ReadBytes(second + (int)(y * secondStride), pb);
                for (int k = 0; k < pa.Length; k += 4)
                {
                    bool clearA = pa[k] == 0, clearB = pb[k] == 0;
                    for (int j = 0; j < 4; j++)
                    {
                        // (the first byte stays each picture's own; the other three come from the
                        // other picture where this one's first byte is 0)
                        uint va = j > 0 && clearA ? pb[k + j] : pa[k + j];
                        uint vb = j > 0 && clearB ? pa[k + j] : pb[k + j];
                        pa[k + j] = (byte)Math.Min(255u, (va * wa + vb * wb) >> 8);
                    }
                }
                vm.WriteBytes(dst + (int)(y * dstStride), pa);
            }
            ArrayPool<byte>.Shared.Return(rowA);
            ArrayPool<byte>.Shared.Return(rowB);
        });

        // START 76042 / 76490 / 85920 (MMX): sepia of BGR pixels, l[2] bytes (rounded down to 24)
        // from l[1] to l[0]: y = (151 b0 + 77 b1 + 29 b2) >> 8 of each pixel's bytes, then its
        // bytes (y * 145, y * 200, y * 240) >> 8
        RegisterNative(["B9D719E48EB9DD041EA49683ADA8C7F1602FB1FC", "649843201017621317B4493924B9AF51F5FDD445"], "sepia",
                       (vm, c, a) => vm.Sepia(c, a, false));
        // Tenki Ane START 66CE2, Ryoumaden 67F82: the same code but for two registers - its first
        // two pixels taken in the other order, which leaves mm4 shifted once, not twice: the third
        // pixel of each 8 (bytes 6-8) is made of bytes 3, 4 and 5 | 8 of the source
        RegisterNative("C49F893EBD8503C88B65BBE87E5BCC02D480EEB5", "sepia (third pixel of 8 off)", (vm, c, a) => vm.Sepia(c, a, true));

        // ADVLOVE START 07730 (the same in all its 19 modules): BGR pixels of a grid copied from
        // l[2] to l[1] at the same places, each 3 bytes, for a dissolve that fills a picture in a
        // dot at a time: l[7] across, l[5] pixels apart, l[8] down, l[6] rows apart, from x l[3],
        // y l[4], rows l[9] pixels wide (the products as the x86 code's 32-bit mul)
        RegisterNative("3C9B3E8E7988F44096B2457F84A86AFF262E6292", "grid24", (vm, c, a) => vm.Grid24(c, a));

        // Love Revo GRAPH.SCN 05314: a line drawn on a 24-bit picture of 800 pixels (rows 2400 bytes)
        // as Bresenham's steps, each step a cross of five pixels set to 00 00 FF (the pixel, the ones
        // before and after it and above and below it). Its arguments in f[900..904] of the task: the
        // first pixel, dx, dy, the step across (bytes) and the step down; the longer of dx and dy
        // steps every time, the other when the error passes it (unsigned, as the x86 code compares)
        RegisterNative("1EEB84D9E6B71BC4228F261804601A0DE7CC824A", "red line", (vm, c, a) => vm.RedLine(c, a));

        // ID OPENING.SCN 00B80: a 400 x 300 picture of 8-bit indexes (l[0]: its 256 dword colours,
        // then the rows bottom up) to 800 x 600 BGR at l[1], each pixel 2 x 2, top down; the
        // colours' bytes times l[2] / 256 unless l[2] is 256 (the opening's fades). The x86 code
        // keeps six tables of the colours shifted in its own module (+0xD70 from its start, 1 KB
        // each: c, c << 24, c >> 8, c << 16, c >> 16, c << 8) and writes each dword of the output
        // as two of them ORed
        RegisterNative("72818DF69CF3389A6BAA8E985D969B1B0B969B1E", "palette8 2x", (vm, c, a) => vm.Palette8Double(c, a));


        // START 7963C / 79A8A / 88BDC (Ero-On! 5EB4A; MMX): a rectangle of 32-bit pixels. l[0]
        // dst, l[1] src, l[2] / l[3] their row strides, l[4] width, l[5] height
        RegisterNative(["6E76FCA4FA78FA7B47C9153B7BFEEA95FF609582", "6F192CD4BA3ACAB3A5F79FE84D6B6CA9A08E6C36", "DD1DC413DD640E00D9D3C42B9FA6555C7A663AB8",
                        "992F9776E50F5FBD5AB6733AD893836B4C13458E"], "copy32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1), sd = vm.NativeArg(a, 2), ss = vm.NativeArg(a, 3);
            uint width = (uint)vm.NativeArg(a, 4), height = (uint)vm.NativeArg(a, 5);
            if (width == 0 || height == 0)
                return;
            long rowBytes = width * 4L;
            if (rowBytes > 0x10000000 || height > 0x1000000)
            {
                vm.RunX86(c, a);
                return;
            }
            var dstSpan = RowsSpan(dst, sd, (int)height, rowBytes);
            if (!Apart(dstSpan, RowsSpan(src, ss, (int)height, rowBytes)))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, (int)dstSpan.Start, (int)dstSpan.Length);
            for (int y = 0; y < height; y++)
                vm.MoveMemory(dst + y * sd, src + y * ss, (int)rowBytes);
        });

        // EFCLIB 1E9E (Re: Rem Plus 2792; Bitch Gakuen and Shimai 285A, Ao no Juuai 1978, Ran→Sem and Boku Igai 2074, Cleavage 1973: other padding): the
        // negative and other fills: l[3] dwords from l[4] to l[0], each XORed with l[5]'s byte in
        // every byte (Yokorenbo EFCLIB 197D reads l[] through the argument block, not a copy of it)
        RegisterNative(["EB59CB1AF7084D666150A58C5866638D49AAC562", "BD87E97A68BDF28ECD10B4E3EBDBD6799D5A0F1D",
                        "997E3DD49B9B61739720F69D2E180ADAC4C9D884", "D299BA54CDEF926F62CDC0733BC018D56CDA54D5",
                        "683B763EC4CA9666F13D288DF45400CB2F498B4E", "D7BB0B77AF051FEA644DBDCBAB9E624522D31AF8",
                        "1FD120C0ED9408FF1CFA70D8D389AE41A6C97FD9", "0AFC04E0141EBB21410CD23BEFECF1869702A705",
                        "17C12A8F901EFC316D09685A7A84F78F067502D2", "4DCD44C703951F8B10388CCB125A577E7A167FAF",
                        "91D56BCF5E3B51B1ECDF5A60CA2B86C6C0D92444"], "xor32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 4);
            uint count = (uint)vm.NativeArg(a, 3), v = (uint)vm.NativeArg(a, 5);
            v |= v << 8;
            v |= v << 16;
            long bytes = count * 4L;
            if (count == 0 || bytes > 0x10000000 || dst != src && !Apart(dst, bytes, src, bytes))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)bytes);
            vm.MapDwords(dst, src, (int)bytes, x => x ^ v);
        });

        // EFCLIB 54A0 / 549E / 6D79 (Chiccha na Hanayome 7766, Yoyogi Hitozuma Senmon Gakuin 3F54,
        // Love & Piss 6693, other padding): l[1] dwords at l[0] inverted in place
        RegisterNative(["4158148EFBFBC3AA4CE88FF4D6D5D2B9C5707615", "8DC1060C677A722C3CACF4865B7E506824EB7942",
                        "863B772CB1F64D67213C7F27F74AEEC6471CBD3A", "98CFC5C0D6A29A93EC9E2A728E0017AEE4027AE1",
                        "459983DF2974D9D4EE797EEC75AAC21D02DC41C9", "13C8A2EA74D9219B5D33A3F1C2B47AE8D9B9B8FA"], "invert32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0);
            uint count = (uint)vm.NativeArg(a, 1);
            if (count == 0 || count > 0x4000000)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)count * 4);
            vm.MapDwords(dst, dst, (int)count * 4, x => ~x);
        });

        // Ero-On! START 5DCCA (MMX): case 0 of its zoom (0x14A3B), a rectangle of 32-bit pixels
        // moved by fx / 16, fy / 16 of a pixel: each byte (p00 (16 - fx)(16 - fy) + p10 fx (16 - fy)
        // + p01 (16 - fx) fy + p11 fx fy) >> 8 in 16 bits, the products whose weight is 0 left
        // out (fx = fy = 0 copies). l[0] dst, l[1] src, l[2] / l[3] their strides, l[4] width,
        // l[5] height, l[6] fx, l[7] fy
        // Gakushoku no Oba-san The Motion START 60920 (v2.48) mixes all four pixels always: those of
        // weight 0 change nothing, so the bytes are the same
        RegisterNative(["1AFA154B046DABF3E9E3ECE7BCD4562FCCFE18D5", "1334F00910E6058676ED3C1D5B6CA7CB30C90737"], "move16",
                       (vm, c, a) => vm.Move16(c, a));

        // Re: Rem Plus START 85774: BGR to 32-bit pixels (bytes FF, B, G, R). l[0] src (rows one
        // after the other), l[1] dst, l[2] width, l[3] height, l[4] dst stride
        RegisterNative("A0298E9169EFB1ED73FB780ABAB186C3C879C91B", "bgr to 32", (vm, c, a) =>
        {
            int src = vm.NativeArg(a, 0), dst = vm.NativeArg(a, 1), width = vm.NativeArg(a, 2), height = vm.NativeArg(a, 3), sd = vm.NativeArg(a, 4);
            if (height == 0)
                return;
            if (width < 0 || height < 0 || width > 0x1000000 || height > 0x100000)
            {
                vm.RunX86(c, a);
                return;
            }
            var dstSpan = RowsSpan(dst, sd, height, width * 4L);
            if (width > 0 && !Apart(dstSpan, (src, (long)width * 3 * height)))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, (int)dstSpan.Start, (int)dstSpan.Length);
            var row = new byte[width * 3];
            var output = new byte[width * 4];
            for (int y = 0; y < height; y++, src += width * 3, dst += sd)
            {
                vm.ReadBytes(src, row);
                for (int x = 0; x < width; x++)
                {
                    output[4 * x] = 0xFF;
                    output[4 * x + 1] = row[3 * x];
                    output[4 * x + 2] = row[3 * x + 1];
                    output[4 * x + 3] = row[3 * x + 2];
                }
                vm.WriteBytes(dst, output);
            }
        });

        // Re: Rem Plus START 857DC: 32-bit pixels to BGR (bytes 1, 2, 3 of each). l[0] src, l[1]
        // dst (rows one after the other), l[2] width, l[3] height, l[4] src stride
        RegisterNative("BF29AD3A71C286A4A98B9FBCE1752CCFA4A5FB6B", "32 to bgr", (vm, c, a) =>
        {
            int src = vm.NativeArg(a, 0), dst = vm.NativeArg(a, 1), width = vm.NativeArg(a, 2), height = vm.NativeArg(a, 3), ss = vm.NativeArg(a, 4);
            if (height == 0)
                return;
            if (width < 0 || height < 0 || width > 0x1000000 || height > 0x100000)
            {
                vm.RunX86(c, a);
                return;
            }
            long dstBytes = (long)width * 3 * height;
            if (width > 0 && !Apart(RowsSpan(src, ss, height, width * 4L), (dst, dstBytes)))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)dstBytes);
            var row = new byte[width * 4];
            var output = new byte[width * 3];
            for (int y = 0; y < height; y++, src += ss, dst += width * 3)
            {
                vm.ReadBytes(src, row);
                for (int x = 0; x < width; x++)
                {
                    output[3 * x] = row[4 * x + 1];
                    output[3 * x + 1] = row[4 * x + 2];
                    output[3 * x + 2] = row[4 * x + 3];
                }
                vm.WriteBytes(dst, output);
            }
        });

        // Oni ga Kuru START D14F0: in the l[1] bytes at l[0], each 81 40 (the full-width space)
        // made 87 40, looked for at every byte (not by characters), as the x86 code counts: a
        // pair needs its second byte inside the l[1] bytes
        RegisterNative("4C42D9E01CAAD99B51CB398660F6EDF9DCC2FE21", "space 8740", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 0), n = vm.NativeArg(a, 1);
            using var verify = vm.VerifyRegion(c, a, p, Math.Max(n, 0));
            if (n == 0 || --n == 0)
                return;
            do
            {
                if (vm.Read16(p) == 0x4081)
                {
                    vm.Write16(p, 0x4087);
                    p += 2;
                    if (--n == 0)
                        break;
                    n--;
                }
                else
                {
                    p++;
                    n--;
                }
            } while (n != 0);
        });

        // Re: Rem Plus START 88FEC: the string at l[1] to l[0] with half-width characters (20-7E)
        // made full-width by the table of words inside the routine (+34h + 2 c); the lead bytes
        // 81-9F and E0-FC take their next byte with them
        RegisterNative("B32EF050EF5EBAAAD4944D5CA7C0946711407AFA", "fullwidth", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1), table = vm.m_nativeTarget + 0x34;
            using var verify = vm.VerifyRegion(c, a, dst, FullWidthLength(vm, src));
            for (int ch; (ch = vm.ReadByte(src)) != 0; )
            {
                if (ch is >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC)
                {
                    vm.Write16(dst, vm.Read16(src));
                    src += 2;
                    dst += 2;
                }
                else if (ch is >= 0x20 and <= 0x7E)
                {
                    vm.Write16(dst, vm.Read16(table + 2 * ch));
                    src++;
                    dst += 2;
                }
                else
                    vm.WriteByte(dst++, vm.ReadByte(src++));
            }
            vm.WriteByte(dst, 0);

            static int FullWidthLength(ScnVm vm, int src)
            {
                int n = 0;
                for (int ch; (ch = vm.ReadByte(src)) != 0 && n < 0x100000; )
                {
                    bool wide = ch is >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC;
                    n += wide || ch is >= 0x20 and <= 0x7E ? 2 : 1;
                    src += wide ? 2 : 1;
                }
                return n + 1;
            }
        });

        // Re: Rem Plus START 8911E: l[2] BGR pixels from l[1] to l[0] with their saturation
        // changed by l[3] through the tables inside the routine (+A72h); Oni ga Kuru D1523: its
        // tables 5 bytes nearer (+A6Dh)
        RegisterNative("ED8F3CADF6C30D98C2133F56F7209213D4423519", "saturation", (vm, c, a) => vm.Saturation(c, a, 0xA72));
        RegisterNative("08CDE22C44BB4C9077EFF9DF15685E56D14C49E4", "saturation", (vm, c, a) => vm.Saturation(c, a, 0xA6D));

        // Re: Rem Plus START 8BB90: swaps l[2] bytes at l[0] and l[1] (dwords, then bytes)
        RegisterNative("341D72D8264C3FAF28CF53828124786719214DCB", "swap", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 0), q = vm.NativeArg(a, 1);
            uint n = (uint)vm.NativeArg(a, 2);
            if (n > 0x10000000)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegions(c, a, (p, (int)n), (q, (int)n));
            if (Apart(p, n, q, n))
            {
                byte[] x = vm.ReadBytes(p, (int)n), y = vm.ReadBytes(q, (int)n);
                vm.WriteBytes(p, y);
                vm.WriteBytes(q, x);
                return;
            }
            // as the x86 code does it, a dword or byte at a time
            for (uint k = n >> 2; k > 0; k--, p += 4, q += 4)
            {
                int x = vm.Read32(p), y = vm.Read32(q);
                vm.Write32(p, y);
                vm.Write32(q, x);
            }
            for (uint k = n & 3; k > 0; k--, p++, q++)
            {
                byte x = vm.ReadByte(p), y = vm.ReadByte(q);
                vm.WriteByte(p, y);
                vm.WriteByte(q, x);
            }
        });

        // Re: Rem Plus START 8BC00: the montage table at b[202] (its size at +4, 24-byte entries
        // from +8) gets its names (16 bytes, up to a 0) in capitals
        RegisterNative("8248DF0D0FB0946C946217CF79FDE27AA4B3F55A", "montage upper", (vm, c, a) =>
        {
            int table = vm.Read32(a.B + 0x328);
            uint count = ((uint)vm.Read32(table + 4) - 8) / 24;
            if (count == 0)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, table + 8, (int)Math.Min(count * 24L, int.MaxValue));
            var name = new byte[16];
            for (int entry = table + 8; count > 0; count--, entry += 24)
            {
                vm.ReadBytes(entry, name);
                int n = name.AsSpan().IndexOf((byte)0);
                UpperAscii(name.AsSpan(0, n < 0 ? 16 : n));
                vm.WriteBytes(entry, name);
            }
        });

        // Re: Rem Plus START 8BC4C: looks the name at l[0] (put in capitals, up to 16 bytes) up in
        // that table by bisection: l[0] = its entry or -1; l[1] the entries, l[2] the length
        // compared (with the 0), l[3] / l[4] the last bounds, l[5] the count
        RegisterNative("D2DBBF7D7496763A3E96AC2A084D0A60D32C885D", "montage find", (vm, c, a) => vm.MontageFind(c, a));

        // Re: Rem Plus START 8BD18 / 8BD38: l[2] subtracted from / added to l[1] dwords at l[0]
        RegisterNative("6ADF303C50268109E441608629A5D7E07752E4D0", "sub32", (vm, c, a) => vm.AddDwords(c, a, -vm.NativeArg(a, 2)));
        RegisterNative("462BA655CE37918B692B5286D22DB1C995B10E25", "add32", (vm, c, a) => vm.AddDwords(c, a, vm.NativeArg(a, 2)));

        // Re: Rem Plus START 8BD58: l[0] = the checksum of l[1] bytes at l[0]: each dword (the
        // last 1-3 bytes as one) added, then rotated right by 3
        RegisterNative("639ACC96A94246D7D1420B3161F2E864AC311BA5", "checksum", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 0);
            uint n = (uint)vm.NativeArg(a, 1), sum = 0;
            using var verify = vm.VerifyRegion(c, a, a.Stack, 4);
            const int Chunk = 1 << 16;
            var buffer = ArrayPool<byte>.Shared.Rent(Chunk);
            for (uint left = n >> 2; left > 0; )
            {
                int words = (int)Math.Min(left, Chunk / 4);
                var span = buffer.AsSpan(0, words * 4);
                vm.ReadBytes(p, span);
                for (int k = 0; k < span.Length; k += 4)
                    sum = BitOperations.RotateRight(sum + BinaryPrimitives.ReadUInt32LittleEndian(span[k..]), 3);
                p += words * 4;
                left -= (uint)words;
            }
            ArrayPool<byte>.Shared.Return(buffer);
            int rest = (int)(n & 3);
            if (rest != 0)
            {
                uint tail = 0;
                for (int k = rest - 1; k >= 0; k--)
                    tail = tail << 8 | vm.ReadByte(p + k);
                sum = BitOperations.RotateRight(sum + tail, 3);
            }
            vm.SetL(a, 0, (int)sum);
        });

        // Re: Rem Plus START 8BD9C: a 28 x 28 mask from the first byte of each pixel of a BGR
        // picture 1280 wide at l[0]: (v << 6) / 255 into l[1] (samples25's code); Oni ga Kuru
        // D419C: 45 x 45 of a picture 1600 wide; Gohoushi Nurse 8D33C and Lovecha 9004C: 24 x 24
        RegisterNative("B0BB28FCE0DED80456A7AC465F671A3E703C7897", "mask28", (vm, c, a) => vm.Samples(c, a, 28));
        RegisterNative("B16300E32869D8C30FCC3BDD27211F7E9544C677", "mask24", (vm, c, a) => vm.Samples(c, a, 24));
        RegisterNative("84BAB7E3B467E7FF146EE14A147E96ABF7740FA0", "mask45", (vm, c, a) => vm.Samples(c, a, 45, 4800));

        // Re: Rem Plus START 904F4: matches the 48-byte records from l[1] (b[93] on to b[92])
        // against the b[94] left in the table at l[2] (40 bytes compared; a matched one is set
        // to -1); a record without its match, and every table record left, gets 1 at +5Ch of
        // the record its first dword points to
        RegisterNative("97B65886703D8A12CE27C061A3EEFBD607A1C556", "match records", (vm, c, a) => vm.MatchRecords(c, a));

        // Libra of the Vampire Princess START E1B0C: mask28 of any size, n x n with n the low byte
        // of l[2] (0: 256). Sorcery Jokers 2184D0: the same from a picture 1920 wide
        RegisterNative("0A844E6B45D4675A2CDE5BA1EA49CCAA0A3AB48B", "mask", (vm, c, a) => vm.Mask(c, a, 3840));
        RegisterNative("CDBE0CBE1850ACA2AC91138D33EEED4284359AE3", "mask 1920", (vm, c, a) => vm.Mask(c, a, 5760));

        // Sorcery Jokers START 2159B8: a blank S25 picture at l[0]: l[1] bytes cleared, then
        // "S25", l[5] frames of l[4] bytes each (their offsets after the header), each l[6] x
        // l[7] at (0, 0) with rows l[3] bytes apart, every row one run of l[6] ABGR pixels (the
        // code dword l[2] << 16: no length before the run, method 4 from l[2] 0x8000) left
        // clear; l[8] counts the frames down to 0. The Japanese Sorcery Jokers' 1EE588: the same
        // but nothing cleared first (l[1] not read)
        RegisterNative("DE3A498EFE2D198ACE0A0AA10C6CD571E986461A", "blank s25", (vm, c, a) => vm.BlankS25(c, a, clear: true));
        RegisterNative("C0A25921BDF8B7EF6B50997CB9E7D82673808205", "blank s25", (vm, c, a) => vm.BlankS25(c, a, clear: false));

        // Libra of the Vampire Princess START F777: the Shift-JIS string at l[0] copied to l[1],
        // each single byte among the first five of l[2] written twice (the sixth is looked at
        // too, but "repne scasb" leaves ecx 0 when it is found there, as when it is not); a lead
        // byte (81-9F, E0-FC) takes the byte after it whatever it is, its 0 too
        RegisterNative("49414E55EAE3AB94EC8890F0BBE7D67BB8039798", "escape copy", (vm, c, a) =>
        {
            int src = vm.NativeArg(a, 0), dst = vm.NativeArg(a, 1), set = vm.NativeArg(a, 2);
            Span<byte> doubled = stackalloc byte[5];
            vm.ReadBytes(set, doubled);
            var output = new List<byte>();
            for (int p = src; ; )
            {
                byte b = vm.ReadByte(p);
                if (b == 0)
                    break;
                if (b is >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC)
                {
                    output.Add(b);
                    output.Add(vm.ReadByte(p + 1));
                    p += 2;
                    continue;
                }
                if (doubled.Contains(b))
                    output.Add(b);
                output.Add(b);
                p++;
            }
            output.Add(0);
            using var verify = vm.VerifyRegion(c, a, dst, output.Count);
            vm.WriteBytes(dst, output.ToArray());
        });

        // Libra of the Vampire Princess START F7C8: the first "[" (l[0] = 1), "{" (2) or lead byte
        // of a double-byte character (81-9F, E0-FC: 3) in the text at l[0], l[1] = its address;
        // l[0] = 0 when there is none before the 0 (l[1] left as it was)
        RegisterNative("B9C872F614C7912A386590D67B7FFBA75C4AF240", "find mark", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 0), kind = 0;
            using var verify = vm.VerifyRegion(c, a, a.Stack, 8);
            for (byte b; (b = vm.ReadByte(p)) != 0; p++)
            {
                kind = b switch
                {
                    (byte)'[' => 1,
                    (byte)'{' => 2,
                    >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC => 3,
                    _ => 0,
                };
                if (kind != 0)
                    break;
            }
            // l[0] is cleared first, then its low byte set
            vm.SetL(a, 0, kind);
            if (kind != 0)
                vm.SetL(a, 1, p);
        });

        // Libra of the Vampire Princess START A27E4: the width of the text at l[0], its letters'
        // widths from the byte table in use (l[2] at first; "[" switches to l[1], "{" to l[3], "]"
        // and "}" back to l[2]), 36 for a double-byte character: l[0] = the width, l[1] = the
        // table in use at the end
        RegisterNative("5B6AFC75F46CBDFF8B9C53955F1445FBF6C4B8B1", "text width", (vm, c, a) => vm.TextWidth(c, a, 0x24));
        // Sorcery Jokers START 1DBB08: the same, 34 for a double-byte character
        RegisterNative("1F28134971F3C9966E2AA8BCC5D672B3034AAE0D", "text width 34", (vm, c, a) => vm.TextWidth(c, a, 0x22));

        // Sorcery Jokers START 215980: the picture at l[0] made relocatable again (what 04B2 did,
        // undone): each frame's pointer and its rows' pointers less the picture's address
        RegisterNative("FC46690390954614B7823E737C55531ED3C6017B", "unrelocate s25", (vm, c, a) =>
        {
            int picture = vm.NativeArg(a, 0), frames = vm.Read32(picture + 4);
            if (frames == 0)
                return;
            if (frames < 0 || frames > 0x100000)
            {
                vm.RunX86(c, a);
                return;
            }
            var regions = new List<(int Start, int Length)> { (picture + 8, 4 * frames) };
            for (int i = 0; i < frames; i++)
                if (vm.Read32(picture + 8 + 4 * i) is var frame and not 0 && vm.Read32(frame + 4) is > 0 and var height)
                    regions.Add((frame + 0x14, 4 * height));
            using var verify = vm.VerifyRegions(c, a, regions.ToArray());
            for (int i = 0; i < frames; i++)
            {
                int at = picture + 8 + 4 * i, frame = vm.Read32(at);
                if (frame == 0)
                    continue;
                vm.Write32(at, frame - picture);
                int height = vm.Read32(frame + 4);
                for (int y = 0; y < height; y++)
                    vm.Write32(frame + 0x14 + 4 * y, vm.Read32(frame + 0x14 + 4 * y) - picture);
            }
        });

        // Sorcery Jokers START 215A56: l[2] BGR pixels from l[1] to l[0], their colour scaled by
        // l[3] towards their brightest channel, which stays: of the two others the least moves by
        // (max - min) * l[3] / 256, the middle one by a dword table after the routine (+0xA7A,
        // four of 512 by which channel is largest; the index ((mid - x) << 8) / (max - min) may
        // be below 0 and reach into the table before) times that / 65536. Divisions as idiv,
        // shifts as sar after the x86 code's rounding towards 0
        RegisterNative("3897C1B201D06481C10CFBDD3B60B45DFCF84934", "saturation", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1);
            uint count = (uint)vm.NativeArg(a, 2);
            int k = vm.NativeArg(a, 3), table = vm.m_nativeTarget + 0xA7A;
            if (count == 0)
                return;
            long bytes = 3L * count;
            if (bytes > 0x10000000 || dst != src && !Apart(dst, bytes, src, bytes))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, (int)bytes);
            static int Sar16(int x) => (x + ((x >> 31) & 0xFFFF)) >> 16;
            static int Sar8(int x) => (x + ((x >> 31) & 0xFF)) >> 8;
            for (int n = 0; n < (int)count; n++, src += 3, dst += 3)
            {
                int b = vm.ReadByte(src), g = vm.ReadByte(src + 1), r = vm.ReadByte(src + 2);
                int T(int at, int index) => vm.Read32(table + at + 4 * index);
                byte nb, ng, nr;
                if (b > g)
                {
                    if (r > b)
                    {
                        int e = unchecked((r - g) * k), q = ((b - g) << 8) / (r - g);
                        (nb, ng, nr) = ((byte)(r - Sar16(unchecked(T(0x1000, q) * e))), (byte)(r - Sar8(e)), (byte)r);
                    }
                    else if (g > r)
                    {
                        int e = unchecked((b - r) * k), q = ((g - r) << 8) / (b - r);
                        (nb, ng, nr) = ((byte)b, (byte)(b - Sar16(unchecked(T(0, q) * e))), (byte)(b - Sar8(e)));
                    }
                    else
                    {
                        int e = unchecked((b - g) * k), q = ((g - r) << 8) / (b - g);
                        (nb, ng, nr) = ((byte)b, (byte)(b - Sar8(e)), (byte)(b - Sar16(unchecked(T(0x1800, q) * e))));
                    }
                }
                else if (r > g)
                {
                    int e = unchecked((r - b) * k), q = ((b - g) << 8) / (r - b);
                    (nb, ng, nr) = ((byte)(r - Sar8(e)), (byte)(r - Sar16(unchecked(T(0x1000, q) * e))), (byte)r);
                }
                else if (b > r)
                {
                    int e = unchecked((g - r) * k), q = ((r - b) << 8) / (g - r);
                    (nb, ng, nr) = ((byte)(g - Sar16(unchecked(T(0x800, q) * e))), (byte)g, (byte)(g - Sar8(e)));
                }
                else if (g == b)
                    (nb, ng, nr) = ((byte)g, (byte)g, (byte)g);
                else
                {
                    int e = unchecked((g - b) * k), q = ((r - b) << 8) / (g - b);
                    (nb, ng, nr) = ((byte)(g - Sar8(e)), (byte)g, (byte)(g - Sar16(unchecked(T(0x800, q) * e))));
                }
                vm.WriteByte(dst, nb);
                vm.WriteByte(dst + 1, ng);
                vm.WriteByte(dst + 2, nr);
            }
        });

        // Sorcery Jokers START 1249E: l[1] = the first byte of the text at l[5] that is not a
        // double-byte character (lead bytes 81-9F, E0-FC take the byte after them, whatever it
        // is), 0 when the text ends first
        RegisterNative("76C5891E51AA8562C14754D009A15228C3B0964E", "skip double bytes", (vm, c, a) =>
        {
            int p = vm.NativeArg(a, 5);
            using var verify = vm.VerifyRegion(c, a, a.Stack + 4, 4);
            byte b;
            while ((b = vm.ReadByte(p)) is >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC)
                p += 2;
            vm.SetL(a, 1, b == 0 ? 0 : p);
        });

        // Sorcery Jokers' save thumbnail (START 21198F; the Japanese release's 1EA55F): 856 x 482
        // from blocks of 2 x 2 of a picture 1920 wide; 211CAE (1EA87E): its 482 rows of 2,568
        // bytes from l[0] (one after the other) to l[1], l[2] apart; 211CFE (1EA8CE): the same
        // made 32-bit
        RegisterNative("1B616D8D7564F0A1C77F845271C312CE3B4D7158", "thumbnail", (vm, c, a) => vm.Thumbnail(c, a, 2, 856, 482, 5760));
        RegisterNative("BE88BAA40723DF58AAAA5A38831998ACFDCB399D", "rows 856 x 482", (vm, c, a) =>
            vm.CopyRows(c, a, vm.NativeArg(a, 1), vm.NativeArg(a, 2), vm.NativeArg(a, 0), 2568, 482, 2568));
        RegisterNative("044D48B9A8BDED69F0BBBBB73EE8C5A6A76C9592", "24 to 32 bits", (vm, c, a) => vm.To32Bits(c, a, 856, 482));
        // Yoyogi Hitozuma Senmon Gakuin START 28408 (v2.37, MMX): its rule wipe, 360,000 pixels of
        // pictures A (l[1]) and B (l[2]) by the mask M (l[3]) into l[0], one after the other; per
        // byte, with words compared signed: m <= max(l[4], 0) gives A's byte, m >= l[4] + l[5]
        // B's, between them t = ((m - l[4]) * q >> 8) & 255 (16-bit words) mixes
        // (A * ((-t) & 255) + B * t) >> 8. q is the dword 0x10000 / l[5] put in both halves of a
        // dword (when it is 0x10000 the words alternate 0 and 1)
        // Cleavage START 290D0 (v2.33) is the same code with other padding; Vanquish START 058A0
        // (v2.33) is Cleavage's for 230,400 pixels
        static void RuleWipe(ScnVm vm, ScnContext c, ScnNativeArgs a, int pixels)
        {
            int dst = vm.NativeArg(a, 0), pa = vm.NativeArg(a, 1), pb = vm.NativeArg(a, 2), pm = vm.NativeArg(a, 3);
            int from = vm.NativeArg(a, 4), span = vm.NativeArg(a, 5);
            if (span == 0 || !Apart(dst, pixels * 4L, pa, pixels * 4L) || !Apart(dst, pixels * 4L, pb, pixels * 4L) || !Apart(dst, pixels * 4L, pm, pixels * 4L))
            {
                vm.RunX86(c, a);
                return;
            }
            short low = (short)Math.Max(from, 0), high = (short)(from + span);
            ushort start = (ushort)from;
            uint quotient = 0x10000u / (uint)span, packed = quotient << 16 | quotient;
            Span<ushort> q = [(ushort)packed, (ushort)(packed >> 16)];
            using var verify = vm.VerifyRegion(c, a, dst, pixels * 4);
            byte[] bytesA = vm.ReadBytes(pa, pixels * 4), bytesB = vm.ReadBytes(pb, pixels * 4), mask = vm.ReadBytes(pm, pixels * 4);
            var output = new byte[pixels * 4];
            for (int i = 0; i < output.Length; i++)
            {
                short m = mask[i];
                bool aboveLow = m > low, belowHigh = high > m, between = aboveLow && belowHigh;
                int t = between ? (ushort)((ushort)(m - start) * q[i & 1]) >> 8 & 0xFF : 0;
                int rest = between ? (ushort)-t & 0xFF : 0;
                int outside = (aboveLow ? 0 : bytesA[i]) | (belowHigh ? 0 : bytesB[i]);
                output[i] = (byte)((ushort)(bytesA[i] * rest + bytesB[i] * t) >> 8 | outside);
            }
            vm.WriteBytes(dst, output);
        }
        RegisterNative(["5A3FAD758A876FE96A7F5B31B97E9D27CEF8C1D4", "0493BD7B4F8D747B0470A7B98BCF1DF1F15FB3DE"], "rule wipe",
            (vm, c, a) => RuleWipe(vm, c, a, 360000));
        // (EDEN IV START 053B8, EDEN V, EDEN ~FINAL~ and both Mahou no Shippo na: Chain Trap's code but
        // for its count of pixels, 230400)
        RegisterNative(["CA6F1073A660B138FD4FF36D3D5EDA9DB3200DCE", "BBC24CD1D8B58992AE0B3CEF80633F1A5A1E1D5C"], "rule wipe",
            (vm, c, a) => RuleWipe(vm, c, a, 230400));
        // Miko Dashi START 0086D (v2.47): l[3] = 0 when the l[2] bytes at l[0] and l[1] are the
        // same (or l[2] is 0), else 1
        RegisterNative("8FB1D89A2807A081E0BB98462D2D0323A39C10E3", "memcmp", (vm, c, a) =>
        {
            int x = vm.NativeArg(a, 0), y = vm.NativeArg(a, 1), count = vm.NativeArg(a, 2);
            if (count < 0 || count > 0x10000000)
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, a.Stack + 12, 4);
            vm.SetL(a, 3, vm.ReadBytes(x, count).AsSpan().SequenceEqual(vm.ReadBytes(y, count)) ? 0 : 1);
        });
        // The Japanese Sorcery Jokers' START 0406D: in three squares of 32 x 32 side by side of a
        // picture 1920 wide at l[0] (none when it is 0), how many pixels' first byte is not 0, into
        // l[1], l[2], l[3]
        // Chiccha na Hanayome START 02184 (v2.50): the same in a picture 1280 wide
        static void Count32(ScnVm vm, ScnContext c, ScnNativeArgs a, int stride)
        {
            int src = vm.NativeArg(a, 0);
            using var verify = vm.VerifyRegion(c, a, a.Stack + 4, 12);
            for (int k = 0; k < 3; k++)
            {
                int count = 0;
                if (src != 0)
                    for (int y = 0; y < 32; y++)
                        for (int x = 0; x < 32; x++)
                            if (vm.ReadByte(src + k * 96 + y * stride + x * 3) != 0)
                                count++;
                vm.SetL(a, 1 + k, count);
            }
        }
        RegisterNative("865BD2B3A91252B3DE759CEDB32B5D7BAC091417", "count 32x32", (vm, c, a) => Count32(vm, c, a, 5760));
        RegisterNative("95504B1B7498BA815BAA8D51A1C93CB297717C8B", "count 32x32", (vm, c, a) => Count32(vm, c, a, 3840));

        // Sorcery Jokers START 211A07: 482 rows of 856 BGR pixels from l[4] (a picture 1920
        // wide) to l[0], one after the other (a byte at a time: blocks that share bytes run as x86)
        RegisterNative("8E6C33413435C5ACB0FE26A1264354E76D077DA0", "copy 856x482", (vm, c, a) =>
        {
            const int Rows = 482, RowBytes = 856 * 3, Stride = 5760;
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 4);
            if (!Apart((dst, (long)Rows * RowBytes), RowsSpan(src, Stride, Rows, RowBytes)))
            {
                vm.RunX86(c, a);
                return;
            }
            using var verify = vm.VerifyRegion(c, a, dst, Rows * RowBytes);
            for (int y = 0; y < Rows; y++)
                vm.WriteBytes(dst + y * RowBytes, vm.ReadBytes(src + y * Stride, RowBytes));
        });
    }

    /// <summary>
    /// Libra of the Vampire Princess START A27E4 (Sorcery Jokers 1DBB08): the width of the text
    /// at l[0], its letters' widths from the byte table in use (l[2] at first; "[" switches to
    /// l[1], "{" to l[3], "]" and "}" back to l[2]), <paramref name="wide"/> for a double-byte
    /// character: l[0] = the width, l[1] = the table in use at the end.
    /// </summary>
    private void TextWidth(ScnContext c, ScnNativeArgs a, int wide)
    {
        int p = NativeArg(a, 0), table = NativeArg(a, 2), width = 0;
        using var verify = VerifyRegion(c, a, a.Stack, 8);
        for (byte b; (b = ReadByte(p)) != 0; )
        {
            switch (b)
            {
                case (byte)'[': table = NativeArg(a, 1); p++; continue;
                case (byte)']' or (byte)'}': table = NativeArg(a, 2); p++; continue;
                case (byte)'{': table = NativeArg(a, 3); p++; continue;
            }
            if (b is >= 0x81 and <= 0x9F or >= 0xE0 and <= 0xFC)
            {
                width += wide;
                p += 2;
                continue;
            }
            width += ReadByte(table + b);
            p++;
        }
        SetL(a, 0, width);
        SetL(a, 1, table);
    }

    /// <summary>
    /// An n x n mask (n the low byte of l[2], 0: 256) at l[1] from the first byte of each pixel of
    /// a BGR picture at l[0] with rows <paramref name="stride"/> bytes apart: (v &lt;&lt; 6) / 255.
    /// </summary>
    private void Mask(ScnContext c, ScnNativeArgs a, int stride)
    {
        int src = NativeArg(a, 0), dst = NativeArg(a, 1), n = (byte)NativeArg(a, 2);
        if (n == 0)
            n = 256;
        using var verify = VerifyRegion(c, a, dst, n * n);
        for (int y = 0; y < n; y++, src += stride)
            for (int x = 0; x < n; x++)
                WriteByte(dst++, (byte)((ReadByte(src + 3 * x) << 6) / 255));
    }

    /// <summary>a-z to A-Z (the x86 code compares signed bytes: 80-FF stay).</summary>
    private static void UpperAscii(Span<byte> bytes)
    {
        foreach (ref byte b in bytes)
            if (b is >= 0x61 and <= 0x7A)
                b -= 0x20;
    }

    /// <summary>dst = f(src) a dword at a time (dst is src or apart from it).</summary>
    private void MapDwords(int dst, int src, int bytes, Func<uint, uint> f)
    {
        const int Chunk = 1 << 16;
        var buffer = ArrayPool<byte>.Shared.Rent(Chunk);
        for (int done = 0; done < bytes; done += Chunk)
        {
            int n = Math.Min(Chunk, bytes - done);
            var span = buffer.AsSpan(0, n);
            ReadBytes(src + done, span);
            var words = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(span);
            for (int k = 0; k < words.Length; k++)
                words[k] = f(words[k]);
            WriteBytes(dst + done, span);
        }
        ArrayPool<byte>.Shared.Return(buffer);
    }

    /// <summary>
    /// A width x height 32-bit picture (l[2], rows l[3] bytes apart) each pixel repeated n times
    /// across and down into l[0] (rows l[1] bytes apart); pictures that share bytes run as x86 code.
    /// With srcBack / dstBack, each row of the picture starts so many bytes before where the last
    /// ended, and each row of n of the output too.
    /// </summary>
    private void EnlargeWhole(ScnContext c, ScnNativeArgs a, int n, int width, int height, int srcBack = 0, int dstBack = 0)
    {
        int dst = NativeArg(a, 0), dstStride = NativeArg(a, 1), src = NativeArg(a, 2), srcStride = NativeArg(a, 3);
        int inBytes = width * 4, outBytes = inBytes * n;
        var target = RowsSpan(dst, dstStride, height * n, outBytes);
        // (rows written over each other: the order the x86 code writes them in tells)
        if (Math.Abs((long)dstStride) < outBytes || dstBack > 0 && dstStride < outBytes + dstBack
            || !Apart(target, RowsSpan(src, srcStride, height, inBytes)))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)target.Start, (int)target.Length);
        var input = new byte[inBytes];
        var output = new byte[outBytes];
        var pixels = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(input.AsSpan());
        var repeated = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(output.AsSpan());
        for (int y = 0; y < height; y++, src += srcStride - srcBack, dst -= dstBack)
        {
            ReadBytes(src, input);
            Repeat(pixels, repeated, n);
            for (int k = 0; k < n; k++, dst += dstStride)
                WriteBytes(dst, output);
        }
    }

    /// <summary>
    /// "mask byte 0": each pixel's first byte times (the mask pixel's second byte + 1), >> 8 (at
    /// most 255 x 256: no overflow, the other bytes kept); four pixels at a time.
    /// </summary>
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveOptimization)]
    private static void MaskByte0(Span<uint> row, ReadOnlySpan<uint> mask)
    {
        int x = 0;
        if (Vector128.IsHardwareAccelerated)
        {
            var low = Vector128.Create(0xFFu);
            for (; x + 4 <= row.Length; x += 4)
            {
                var p = Vector128.Create(row.Slice(x, 4));
                var m = Vector128.Create(mask.Slice(x, 4));
                var k = (Vector128.ShiftRightLogical(m, 8) & low) + Vector128.Create(1u);
                var b = Vector128.ShiftRightLogical((p & low) * k, 8);
                ((p & ~low) | b).CopyTo(row.Slice(x, 4));
            }
        }
        for (; x < row.Length; x++)
            row[x] = row[x] & 0xFFFFFF00 | (row[x] & 0xFF) * ((mask[x] >> 8 & 0xFF) + 1) >> 8;
    }

    /// <summary>Each pixel of <paramref name="pixels"/> n times into <paramref name="repeated"/> (n twos and threes: four pixels at a time).</summary>
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveOptimization)]
    private static void Repeat(ReadOnlySpan<uint> pixels, Span<uint> repeated, int n)
    {
        int x = 0;
        if (Vector128.IsHardwareAccelerated && n is 2 or 3)
        {
            for (; x + 4 <= pixels.Length; x += 4)
            {
                var v = Vector128.Create(pixels.Slice(x, 4));
                var o = repeated.Slice(x * n, 4 * n);
                if (n == 2)
                {
                    Vector128.Shuffle(v, Vector128.Create(0u, 0, 1, 1)).CopyTo(o);
                    Vector128.Shuffle(v, Vector128.Create(2u, 2, 3, 3)).CopyTo(o[4..]);
                }
                else
                {
                    Vector128.Shuffle(v, Vector128.Create(0u, 0, 0, 1)).CopyTo(o);
                    Vector128.Shuffle(v, Vector128.Create(1u, 1, 2, 2)).CopyTo(o[4..]);
                    Vector128.Shuffle(v, Vector128.Create(2u, 3, 3, 3)).CopyTo(o[8..]);
                }
            }
        }
        for (; x < pixels.Length; x++)
            for (int k = 0; k < n; k++)
                repeated[x * n + k] = pixels[x];
    }

    /// <summary>
    /// Nukitashi's frame cleared in a 348 x 208 32-bit picture at l[0] (rows l[1] bytes apart):
    /// l[2] rows at the top, l[3] at the bottom, and between them l[4] pixels at the left and
    /// l[5] at the right. A count of 0 runs as x86 code (it would go round 4 billion times).
    /// </summary>
    private void ClearFrame(ScnContext c, ScnNativeArgs a)
    {
        const int Width = 348, Height = 208;
        int dst = NativeArg(a, 0), stride = NativeArg(a, 1), top = NativeArg(a, 2), bottom = NativeArg(a, 3);
        int left = NativeArg(a, 4), right = NativeArg(a, 5), middle = Height - top - bottom;
        if (top <= 0 || bottom <= 0 || left <= 0 || right <= 0 || middle <= 0 || top > Height || bottom > Height
            || left > Width || right > Width || stride < Width * 4)
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, dst, (Height - 1) * stride + Width * 4);
        for (int y = 0; y < top; y++)
            FillMemory(dst + y * stride, Width * 4, 0);
        for (int y = 0; y < bottom; y++)
            FillMemory(dst + (Height - bottom + y) * stride, Width * 4, 0);
        for (int y = 0; y < middle; y++)
        {
            FillMemory(dst + (top + y) * stride, left * 4, 0);
            FillMemory(dst + (top + y) * stride + (Width - right) * 4, right * 4, 0);
        }
    }

    /// <summary>
    /// pairs x 2 by pairRows x 2 32-bit pixels (l[2], rows l[3] bytes apart) into pairs x 3 by
    /// pairRows x 3 (l[0], rows l[1] apart), 2 x 2 into 3 x 3; each pair of rows srcBack bytes
    /// before where the last ended (two rows on), each row of three dstBack bytes before.
    /// </summary>
    private void EnlargeThreeHalves(ScnContext c, ScnNativeArgs a, int pairs, int pairRows, int srcBack = 0, int dstBack = 0)
    {
        int inBytes = pairs * 8, outBytes = pairs * 12;
        int dst = NativeArg(a, 0), dstStride = NativeArg(a, 1), src = NativeArg(a, 2), srcStride = NativeArg(a, 3);
        var target = RowsSpan(dst, dstStride, pairRows * 3, outBytes);
        if (dstStride < outBytes + dstBack || srcStride < inBytes || !Apart(target, RowsSpan(src, srcStride, pairRows * 2, inBytes)))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)target.Start, (int)target.Length);
        var top = new byte[inBytes];
        var bottom = new byte[inBytes];
        for (int y = 0; y < pairRows; y++)
        {
            int from = src + y * (2 * srcStride - srcBack), to = dst + y * (3 * dstStride - dstBack);
            ReadBytes(from, top);
            ReadBytes(from + srcStride, bottom);
            var r0 = Bytes(to, outBytes);
            var r1 = Bytes(to + dstStride, outBytes);
            var r2 = Bytes(to + 2 * dstStride, outBytes);
            for (int i = 0, o = 0; i < inBytes; i += 8, o += 12)
                for (int k = 0; k < 4; k++)
                {
                    int pa = top[i + k], pb = top[i + 4 + k], pc = bottom[i + k], pd = bottom[i + 4 + k];
                    r0[o + k] = (byte)pa;
                    r0[o + 4 + k] = (byte)((pa + pb) >> 1);
                    r0[o + 8 + k] = (byte)pb;
                    r1[o + k] = (byte)((pa + pc) >> 1);
                    r1[o + 4 + k] = (byte)((pa + pb + pc + pd) >> 2);
                    r1[o + 8 + k] = (byte)((pb + pd) >> 1);
                    r2[o + k] = (byte)pc;
                    r2[o + 4 + k] = (byte)((pc + pd) >> 1);
                    r2[o + 8 + k] = (byte)pd;
                }
        }
    }

    /// <summary>Rows of rowBytes from src (rows srcStride apart) to dst (dstStride apart); blocks that share bytes run as x86 code.</summary>
    private void CopyRows(ScnContext c, ScnNativeArgs a, int dst, int dstStride, int src, int srcStride, int rows, int rowBytes)
    {
        var target = RowsSpan(dst, dstStride, rows, rowBytes);
        if (Math.Abs((long)dstStride) < rowBytes || !Apart(target, RowsSpan(src, srcStride, rows, rowBytes)))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)target.Start, (int)target.Length);
        var row = new byte[rowBytes];
        for (int y = 0; y < rows; y++)
        {
            ReadBytes(src + y * srcStride, row);
            WriteBytes(dst + y * dstStride, row);
        }
    }

    private void XorStream(ScnContext c, ScnNativeArgs a, int count)
    {
        uint key = (uint)NativeArg(a, 0);
        int at = NativeArg(a, 1);
        using var verify = VerifyRegion(c, a, at, count * 4);
        var bytes = ReadBytes(at, count * 4);
        var words = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(bytes.AsSpan());
        for (int i = 0; i < words.Length; i++)
        {
            words[i] ^= key;
            key = System.Buffers.Binary.BinaryPrimitives.ReverseEndianness(System.Numerics.BitOperations.RotateLeft(key + 1, 3));
        }
        WriteBytes(at, bytes);
    }

    /// <summary>Love Revo's red line (see its registration).</summary>
    private void RedLine(ScnContext c, ScnNativeArgs a)
    {
        int at = Read32(a.F + 0xE10), step = Read32(a.F + 0xE1C), down = Read32(a.F + 0xE20);
        uint dx = (uint)Read32(a.F + 0xE14), dy = (uint)Read32(a.F + 0xE18);
        // the longer side's count of steps (0: the x86 loop runs 2^32 times)
        bool across = dx > dy;
        uint count = across ? dx : dy, other = across ? dy : dx;
        int main = across ? step : down, side = across ? down : step;
        if (count == 0 || count > 0x100000)
        {
            RunX86(c, a);
            return;
        }
        // the cross of every step: its place before the step (the region the x86 code writes)
        var places = new int[count];
        uint error = count >> 1;
        for (uint n = 0; n < count; n++)
        {
            places[n] = at;
            at += main;
            error += other;
            if (error >= count)
            {
                error -= count;
                at += side;
            }
        }
        long low = places.Min() - 2400L, high = places.Max() + 2403L;
        if (low < 0 || high - low > 0x10000000)
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)low, (int)(high - low));
        // the bytes in the x86 code's order (a step's cross may overlap the next one's)
        ReadOnlySpan<int> offsets = [0, 1, 2, 3, 4, 5, -3, -2, -1, 0x960, 0x961, 0x962, -0x960, -0x95F, -0x95E];
        ReadOnlySpan<byte> values = [0, 0, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF];
        foreach (int place in places)
            for (int k = 0; k < offsets.Length; k++)
                WriteByte(place + offsets[k], values[k]);
    }

    /// <summary>ADVLOVE's grid24 (see its registration).</summary>
    private void Grid24(ScnContext c, ScnNativeArgs a)
    {
        uint width = (uint)NativeArg(a, 9);
        uint start = ((uint)NativeArg(a, 4) * width + (uint)NativeArg(a, 3)) * 3;
        uint across = (uint)NativeArg(a, 7), down = (uint)NativeArg(a, 8);
        uint step = 3 * (uint)NativeArg(a, 5), rowStep = 3 * (uint)NativeArg(a, 6) * width;
        int dst = NativeArg(a, 1) + (int)start, src = NativeArg(a, 2) + (int)start;
        // counts of 0 make the x86 loops run 2^32 times; steps past 2 GB wrap around
        long extent = (long)(down - 1) * rowStep + (long)(across - 1) * step + 3;
        if (across == 0 || down == 0 || step > 0x10000000 || rowStep > 0x10000000 || extent > 0x10000000
            || dst != src && !Apart(dst, extent, src, extent) || !IsContiguous(dst, (int)extent) || !IsContiguous(src, (int)extent))
        {
            RunX86(c, a);
            return;
        }
        if (dst == src)
            return;
        using var verify = VerifyRegion(c, a, dst, (int)extent);
        var to = Bytes(dst, (int)extent);
        ReadOnlySpan<byte> from = Bytes(src, (int)extent);
        // (steps of 0 copy the same pixel again: once is the same)
        uint rows = rowStep == 0 ? 1 : down, columns = step == 0 ? 1 : across;
        for (long j = 0, row = 0; j < rows; j++, row += rowStep)
            for (long i = 0, at = row; i < columns; i++, at += step)
                from.Slice((int)at, 3).CopyTo(to.Slice((int)at, 3));
    }

    /// <summary>ID's palette8 2x (see its registration).</summary>
    private void Palette8Double(ScnContext c, ScnNativeArgs a)
    {
        const int Width = 400, Height = 300, Out = Width * 2 * 3;
        int source = NativeArg(a, 0), dst = NativeArg(a, 1);
        uint scale = (uint)NativeArg(a, 2);
        int tables = m_nativeTarget - 0xB80 + 0xD70;
        if (!Apart(dst, Out * Height * 2, source, 0x400 + Width * Height) || !Apart(dst, Out * Height * 2, tables, 0x1800))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegions(c, a, (dst, Out * Height * 2), (tables, 0x1800));
        Span<uint> colour = stackalloc uint[256];
        for (int i = 0; i < 256; i++)
        {
            uint e = (uint)Read32(source + 4 * i);
            if (scale != 0x100)
            {
                // each byte times l[2] (mul: the low 32 bits) >> 8, put together as the x86 code ORs them
                uint T(int shift) => ((e >> shift) & 0xFF) * scale >> 8;
                uint ebx = ((T(24) << 8 | T(16)) << 8 | T(8)) << 8;
                e = T(0) | ebx;
            }
            colour[i] = e;
            Write32(tables + 4 * i, (int)e);
            Write32(tables + 0x400 + 4 * i, (int)(e << 24));
            Write32(tables + 0x800 + 4 * i, (int)(e >> 8));
            Write32(tables + 0xC00 + 4 * i, (int)(e << 16));
            Write32(tables + 0x1000 + 4 * i, (int)(e >> 16));
            Write32(tables + 0x1400 + 4 * i, (int)(e << 8));
        }
        var line = new byte[Out];
        var words = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(line.AsSpan());
        for (int y = 0; y < Height; y++)
        {
            ReadOnlySpan<byte> row = Bytes(source + 0x400 + (Height - 1 - y) * Width, Width);
            for (int x = 0; x < Width; x += 2)
            {
                uint p = colour[row[x]], q = colour[row[x + 1]];
                int k = x / 2 * 3;
                words[k] = p | p << 24;
                words[k + 1] = p >> 8 | q << 16;
                words[k + 2] = q >> 16 | q << 8;
            }
            WriteBytes(dst + 2 * y * Out, line);
            WriteBytes(dst + (2 * y + 1) * Out, line);
        }
    }

    /// <summary>The sepia routine (NativeRoutines "sepia"); <paramref name="thirdOff"/>: Tenki Ane's build.</summary>
    private void Sepia(ScnContext c, ScnNativeArgs a, bool thirdOff)
    {
        int dst = NativeArg(a, 0), src = NativeArg(a, 1);
        uint count = (uint)NativeArg(a, 2);
        long bytes = count / 24 * 24L;
        // under 24 bytes the x86 loop's count wraps round
        if (bytes == 0 || dst != src && !Apart(dst, bytes, src, bytes))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, dst, (int)bytes);
        const int Chunk = 24 * 4096;
        var buffer = ArrayPool<byte>.Shared.Rent(Chunk);
        (int, int, int) third = default;
        for (long done = 0; done < bytes; done += Chunk)
        {
            int n = (int)Math.Min(Chunk, bytes - done);
            var span = buffer.AsSpan(0, n);
            ReadBytes(src + (int)done, span);
            for (int i = 0; i < n; i += 3)
            {
                // (Tenki Ane: the third pixel of each 24 bytes from bytes 3, 4 and 5 | 8, before any is written)
                int b0 = span[i], b1 = span[i + 1], b2 = span[i + 2];
                if (thirdOff && i % 24 == 0)
                    third = (span[i + 3], span[i + 4], span[i + 5] | span[i + 8]);
                if (thirdOff && i % 24 == 6)
                    (b0, b1, b2) = third;
                int y = (b0 * 151 + b1 * 77 + b2 * 29) >> 8;
                span[i] = (byte)(y * 145 >> 8);
                span[i + 1] = (byte)(y * 200 >> 8);
                span[i + 2] = (byte)(y * 240 >> 8);
            }
            WriteBytes(dst + (int)done, span);
        }
        ArrayPool<byte>.Shared.Return(buffer);
    }

    private void Thumbnail(ScnContext c, ScnNativeArgs a, int block, int columns, int rows, int stride = 2400) =>
        Thumbnail(c, a, block, columns, rows, NativeArg(a, 0), NativeArg(a, 4), stride);

    /// <summary>
    /// Each byte the average of a block of block x block pixels of a BGR picture (rows of
    /// <paramref name="stride"/> bytes; 800 x 600 unless said), written one row after the other or
    /// rows <paramref name="dstStride"/> bytes apart.
    /// </summary>
    private void Thumbnail(ScnContext c, ScnNativeArgs a, int block, int columns, int rows, int dst, int src, int stride = 2400, int dstStride = 0)
    {
        int rowBytes = columns * 3, inRows = rows * block;
        dstStride = dstStride == 0 ? rowBytes : dstStride;
        int outBytes = (rows - 1) * dstStride + rowBytes;
        if (!Apart(dst, outBytes, src, (long)stride * inRows))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, dst, outBytes);
        byte[] picture = ReadBytes(src, stride * (inRows - 1) + columns * block * 3);
        // Rows apart: the bytes between them stay as they are
        var output = dstStride == rowBytes ? new byte[outBytes] : ReadBytes(dst, outBytes);
        for (int by = 0; by < rows; by++)
        {
            int o = by * dstStride;
            for (int bx = 0; bx < columns; bx++)
                for (int k = 0; k < 3; k++)
                {
                    int sum = 0;
                    for (int y = 0; y < block; y++)
                    {
                        int p = (by * block + y) * stride + bx * block * 3 + k;
                        for (int x = 0; x < block; x++, p += 3)
                            sum += picture[p];
                    }
                    output[o++] = (byte)(sum / (block * block));
                }
        }
        WriteBytes(dst, output);
    }

    private void BlockCopy(ScnContext c, ScnNativeArgs a, int rows, int rowBytes, int stride)
    {
        int src = NativeArg(a, 0), dst = NativeArg(a, 1);
        var dstSpan = RowsSpan(dst, stride, rows, rowBytes);
        if (!Apart(dstSpan, (src, (long)rows * rowBytes)))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)dstSpan.Start, (int)dstSpan.Length);
        for (int y = 0; y < rows; y++)
            MoveMemory(dst + y * stride, src + y * rowBytes, rowBytes);
    }

    /// <summary>The blank S25 picture of Sorcery Jokers' saves (above), its l[1] bytes cleared first or not.</summary>
    private void BlankS25(ScnContext c, ScnNativeArgs a, bool clear)
    {
        int dst = NativeArg(a, 0), bytes = NativeArg(a, 1), code = NativeArg(a, 2), stride = NativeArg(a, 3);
        int frameBytes = NativeArg(a, 4), frames = NativeArg(a, 5), w = NativeArg(a, 6), h = NativeArg(a, 7);
        long written = 8L + 4L * frames + (long)frameBytes * (frames - 1) + 0x14 + 4L * h + (long)stride * (h - 1) + 8;
        // Counts the x86 code would take round 4 billion times, or that write past the bytes cleared
        if (frames <= 0 || h <= 0 || frameBytes < 0 || stride < 0 || (clear ? bytes < 0 || written > bytes : written > 0x10000000))
        {
            RunX86(c, a);
            return;
        }
        int region = clear ? bytes : (int)written;
        using var verify = VerifyRegions(c, a, (dst, region), (a.Stack + 32, 4));
        if (clear)
            FillMemory(dst, bytes, 0);
        Write32(dst, 0x353253);
        Write32(dst + 4, frames);
        int frame = dst + 8 + 4 * frames;
        for (int f = 0; f < frames; f++)
            Write32(dst + 8 + 4 * f, 4 * frames + 8 + f * frameBytes);
        for (int f = 0; f < frames; f++, frame += frameBytes)
        {
            Write32(frame, w);
            Write32(frame + 4, h);
            if (!clear)
            {
                Write32(frame + 8, 0);
                Write32(frame + 0xC, 0);
                Write32(frame + 0x10, 0);
            }
            int rows = frame + 0x14, row = rows + 4 * h;
            for (int y = 0; y < h; y++)
                Write32(rows + 4 * y, row + y * stride - dst);
            for (int y = 0; y < h; y++, row += stride)
            {
                Write32(row, code << 16);
                Write32(row + 4, w);
            }
        }
        SetL(a, 8, 0);
    }

    /// <summary>
    /// n x n samples of the first byte of 24-bit pixels from l[0] (rows <paramref name="stride"/>
    /// bytes apart) to l[1], each b * 64 / 255, in the x86 code's order.
    /// </summary>
    private void Samples(ScnContext c, ScnNativeArgs a, int n, int stride = 3840)
    {
        int src = NativeArg(a, 0), dst = NativeArg(a, 1);
        using var verify = VerifyRegion(c, a, dst, n * n);
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                WriteByte(dst++, (byte)((ReadByte(src + y * stride + x * 3) << 6) / 255));
    }

    /// <summary>
    /// width x height pixels of 24 bits at l[0] (one after the other) into 32 bits at l[1] (rows
    /// l[2] bytes apart): FF, then the pixel's three bytes; rows that overlap the source, or
    /// closer than a row, run as x86 code.
    /// </summary>
    private void To32Bits(ScnContext c, ScnNativeArgs a, int width, int height)
    {
        int src = NativeArg(a, 0), dst = NativeArg(a, 1), stride = NativeArg(a, 2);
        var target = RowsSpan(dst, stride, height, width * 4);
        if (Math.Abs((long)stride) < width * 4 || !Apart(target, (src, (long)width * 3 * height)))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)target.Start, (int)target.Length);
        var input = new byte[width * 3];
        for (int y = 0; y < height; y++, src += width * 3, dst += stride)
        {
            ReadBytes(src, input);
            var row = Bytes(dst, width * 4);
            for (int x = 0; x < width; x++)
            {
                row[4 * x] = 0xFF;
                row[4 * x + 1] = input[3 * x];
                row[4 * x + 2] = input[3 * x + 1];
                row[4 * x + 3] = input[3 * x + 2];
            }
        }
    }

    private void Move16(ScnContext c, ScnNativeArgs a)
    {
        int dst = NativeArg(a, 0), src = NativeArg(a, 1), sd = NativeArg(a, 2), ss = NativeArg(a, 3);
        int width = NativeArg(a, 4), height = NativeArg(a, 5);
        uint fx = (uint)NativeArg(a, 6), fy = (uint)NativeArg(a, 7);
        // a width or height of 0 makes the x86 loops wrap round
        if (width <= 0 || height <= 0 || width > 0x100000 || height > 0x100000)
        {
            RunX86(c, a);
            return;
        }
        bool right = fx != 0, below = fy != 0;
        var dstSpan = RowsSpan(dst, sd, height, width * 4L);
        if (!Apart(dstSpan, RowsSpan(src, ss, height + (below ? 1 : 0), (width + (right ? 1 : 0)) * 4L)))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, (int)dstSpan.Start, (int)dstSpan.Length);
        if (!right && !below)
        {
            for (int y = 0; y < height; y++)
                MoveMemory(dst + y * sd, src + y * ss, width * 4);
            return;
        }
        // the weights as the MMX code has them: the low words of the products
        uint w00 = (ushort)((16 - fx) * (16 - fy)), w10 = (ushort)(fx * (16 - fy)), w01 = (ushort)((16 - fx) * fy), w11 = (ushort)(fx * fy);
        int inBytes = (width + (right ? 1 : 0)) * 4;
        var top = new byte[inBytes];
        var bottom = below ? new byte[inBytes] : top;
        var output = new byte[width * 4];
        for (int y = 0; y < height; y++)
        {
            ReadBytes(src + y * ss, top);
            if (below)
                ReadBytes(src + y * ss + ss, bottom);
            for (int i = 0; i < output.Length; i++)
            {
                uint sum = top[i] * w00;
                if (right)
                    sum += top[i + 4] * w10;
                if (below)
                    sum += bottom[i] * w01;
                if (right && below)
                    sum += bottom[i + 4] * w11;
                output[i] = (byte)((sum & 0xFFFF) >> 8);
            }
            WriteBytes(dst + y * sd, output);
        }
    }

    private void Saturation(ScnContext c, ScnNativeArgs a, int tableOffset)
    {
        int dst = NativeArg(a, 0), src = NativeArg(a, 1), k = NativeArg(a, 3);
        uint count = (uint)NativeArg(a, 2);
        int tables = m_nativeTarget + tableOffset;
        if (count == 0)
            return;
        long bytes = count * 3L;
        if (bytes > 0x10000000)
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, dst, (int)bytes);
        if (dst == src || Apart(dst, bytes, src, bytes))
        {
            byte[] pixels = ReadBytes(src, (int)bytes);
            for (int i = 0; i < pixels.Length; i += 3)
                (pixels[i], pixels[i + 1], pixels[i + 2]) = SaturationPixel(tables, k, pixels[i], pixels[i + 1], pixels[i + 2]);
            WriteBytes(dst, pixels);
            return;
        }
        // blocks that overlap: a pixel read, then written, as the x86 code goes
        for (uint n = 0; n < count; n++, src += 3, dst += 3)
        {
            var (d0, d1, d2) = SaturationPixel(tables, k, ReadByte(src), ReadByte(src + 1), ReadByte(src + 2));
            WriteByte(dst, d0);
            WriteByte(dst + 1, d1);
            WriteByte(dst + 2, d2);
        }
    }

    /// <summary>
    /// A pixel of 8911E: with max and min of its bytes and t a table entry (by which byte is
    /// the largest) at ((mid - min) &lt;&lt; 8) / (max - min), a byte becomes max - (t (max - min) k) / 65536
    /// or max - ((max - min) k) / 256 (divisions towards 0, in 32 bits).
    /// </summary>
    private (byte, byte, byte) SaturationPixel(int tables, int k, int b, int g, int r)
    {
        int Down(int table, int numerator, int range, out int coarse)
        {
            int e = unchecked(range * k);
            int q = (numerator << 8) / range;
            int product = unchecked(Read32(table + 4 * q) * e);
            coarse = (e < 0 ? e + 0xFF : e) >> 8;
            return (product < 0 ? product + 0xFFFF : product) >> 16;
        }
        int v1, v2;
        if (b > g)
        {
            if (r > b)
            {
                v1 = Down(tables + 0x1000, b - g, r - g, out v2);
                return ((byte)(r - v1), (byte)(r - v2), (byte)r);
            }
            if (g > r)
            {
                v1 = Down(tables, g - r, b - r, out v2);
                return ((byte)b, (byte)(b - v1), (byte)(b - v2));
            }
            v1 = Down(tables + 0x1800, g - r, b - g, out v2);
            return ((byte)b, (byte)(b - v2), (byte)(b - v1));
        }
        if (r > g)
        {
            v1 = Down(tables + 0x1000, b - g, r - b, out v2);
            return ((byte)(r - v2), (byte)(r - v1), (byte)r);
        }
        if (b > r)
        {
            v1 = Down(tables + 0x800, r - b, g - r, out v2);
            return ((byte)(g - v1), (byte)g, (byte)(g - v2));
        }
        if (g == b)
            return ((byte)g, (byte)g, (byte)g);
        v1 = Down(tables + 0x800, r - b, g - b, out v2);
        return ((byte)(g - v2), (byte)g, (byte)(g - v1));
    }

    private void MontageFind(ScnContext c, ScnNativeArgs a)
    {
        int key = NativeArg(a, 0);
        int table = Read32(a.B + 0x328);
        int entries = table + 8;
        int count = (int)(((uint)Read32(table + 4) - 8) / 24);
        using var verify = VerifyRegions(c, a, (a.Stack, 24), (key, 16));
        SetL(a, 1, entries);
        SetL(a, 5, count);
        SetL(a, 4, count - 1);
        SetL(a, 3, 0);
        var name = ReadBytes(key, 16);
        int end = name.AsSpan().IndexOf((byte)0);
        int length = end < 0 ? 16 : end + 1;
        UpperAscii(name.AsSpan(0, length));
        WriteBytes(key, name.AsSpan(0, length));
        SetL(a, 2, length);
        var probe = new byte[length];
        // repe cmpsb: 0 when the length is the same, else the signed order of the first byte
        // that differs (the x86 code's jge)
        int Compare(int index)
        {
            ReadBytes(entries + unchecked(index * 24), probe);
            int at = probe.AsSpan().CommonPrefixLength(name.AsSpan(0, length));
            return at == length ? 0 : (sbyte)probe[at] > (sbyte)name[at] ? 1 : -1;
        }
        int low = 0, high = count - 1, found;
        while (true)
        {
            if (low >= high)
            {
                found = low;
                if (Compare(found) != 0)
                {
                    SetL(a, 0, -1);
                    return;
                }
                break;
            }
            int middle = (int)((uint)(low + high) >> 1);
            int order = Compare(middle);
            if (order == 0)
            {
                found = middle;
                break;
            }
            if (order > 0)
                SetL(a, 4, high = middle - 1);
            else
                SetL(a, 3, low = middle + 1);
        }
        SetL(a, 0, entries + unchecked(found * 24));
    }

    private void AddDwords(ScnContext c, ScnNativeArgs a, int value)
    {
        int p = NativeArg(a, 0);
        uint count = (uint)NativeArg(a, 1);
        if (count > 0x4000000)
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegion(c, a, p, (int)count * 4);
        MapDwords(p, p, (int)count * 4, x => unchecked(x + (uint)value));
    }

    private void MatchRecords(ScnContext c, ScnNativeArgs a)
    {
        int b = a.B, l = a.Stack;
        using var verify = VerifyRegions(c, a, (b + 0x170, 12), (l, 12));
        var record = new byte[40];
        var other = new byte[40];
        while (Read32(b + 0x174) != Read32(b + 0x170))
        {
            bool matched = false;
            int left = Read32(b + 0x178);
            if (left != 0)
            {
                ReadBytes(Read32(l + 4), record);
                for (int entry = Read32(l + 8); ; entry += 0x30)
                {
                    if (Read32(entry) == -1)
                        continue;
                    ReadBytes(entry, other);
                    if (record.AsSpan().SequenceEqual(other))
                    {
                        Write32(entry, -1);
                        Write32(b + 0x178, Read32(b + 0x178) - 1);
                        matched = true;
                        break;
                    }
                    if (--left == 0)
                        break;
                }
            }
            if (!matched)
                Write32(Read32(Read32(l + 4)) + 0x5C, 1);
            Write32(b + 0x174, Read32(b + 0x174) + 0x30);
            Write32(l + 4, Read32(l + 4) + 0x30);
        }
        if (Read32(b + 0x178) == 0)
            return;
        for (int entry = Read32(l + 8); ; entry += 0x30)
        {
            if (Read32(entry) != -1)
                Write32(Read32(entry) + 0x5C, 1);
            int left = Read32(b + 0x178) - 1;
            Write32(b + 0x178, left);
            if (left == 0)
                break;
        }
    }
}
