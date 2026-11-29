// C# versions of embedded x86 routines that run hot, written by hand: faster still than their
// X86Jit translation (Vector128, all cores). Each is found by the signature of the whole routine
// (X86Routine.Signature) and must give the bytes the x86 code gives; VerifyNatives runs the
// interpreter as well and compares (for tests).
//
// Most come in builds with the same instructions: the v2.47 one ends with "ret 4", the v2.49 one
// (which v2.50 games share for some routines) with "ret"; the padding between their blocks
// differs too, so their signatures do. Some games carry builds of their own (a v2.50 scale32 of
// v2.47's blocks with "ret", an SSE2 one, Can Fes!'s): each is registered with its signature.

using System.Runtime.Intrinsics;

namespace OpenShiina.Scripting;

public sealed partial class ScnVm
{
    /// <summary>Run each replaced routine on the interpreter too and compare the results.</summary>
    public bool VerifyNatives { get; set; }

    /// <summary>With VerifyNatives: only the routines whose signatures start with one of these (none: all).</summary>
    public IReadOnlyList<string>? VerifyOnly { get; set; }

    // START 75C3D of Oreimo (6A6ED Azu, 5D88B Ero-On!, 75ED7 Homu, 76167 Yuru, 76687 Nyaru, 76647
    // Rikka, 76097 Sena, 760B7 Kuroneko): xors count dwords at l[1] with a key stream from l[0]
    // (xor [ebx],eax / inc eax / rol eax,3 / bswap eax), count a constant of each game (Oreimo
    // 0xD94A4: 3.5 MB, 21 ms a call translated). Found by its bytes with the count left open,
    // ending with "ret 4" (v2.47) or "ret".
    private static readonly byte[] s_xorStreamHead = Convert.FromHexString("9C608B6C242883EC24FF7500FF7504FF7508FF750CFF75108B34248B068B5E04B9");
    private static readonly byte[] s_xorStreamTail = Convert.FromHexString("31034083C304C1C0030FC84975F283C438619D");

    /// <summary>A C# version for the routine at <paramref name="address"/> found by its bytes, or null.</summary>
    private (string Name, NativeRoutine Run)? NativeByPattern(int address)
    {
        int length = s_xorStreamHead.Length + 4 + s_xorStreamTail.Length;
        byte[] code = ReadBytes(address, length + 3);
        if (!code.AsSpan(0, s_xorStreamHead.Length).SequenceEqual(s_xorStreamHead)
            || !code.AsSpan(s_xorStreamHead.Length + 4, s_xorStreamTail.Length).SequenceEqual(s_xorStreamTail)
            || !(code[length] == 0xC3 || code[length] == 0xC2 && code[length + 1] == 4 && code[length + 2] == 0))
            return null;
        int count = BitConverter.ToInt32(code, s_xorStreamHead.Length);
        if (count <= 0 || count > 0x4000000)
            return null;
        return ("xorstream", new NativeRoutine((vm, c, a) =>
        {
            uint key = (uint)vm.NativeArg(a, 0);
            int buffer = vm.NativeArg(a, 1);
            using var verify = vm.VerifyRegion(c, a, buffer, count * 4);
            byte[] bytes = vm.ReadBytes(buffer, count * 4);
            var words = System.Runtime.InteropServices.MemoryMarshal.Cast<byte, uint>(bytes.AsSpan());
            for (int i = 0; i < words.Length; i++)
            {
                words[i] ^= key;
                key = System.Buffers.Binary.BinaryPrimitives.ReverseEndianness(System.Numerics.BitOperations.RotateLeft(key + 1, 3));
            }
            vm.WriteBytes(buffer, bytes);
        }));
    }

    private void RegisterNativeKernels()
    {
        // Sorcery Jokers START 429E0 (MMX): a 1280 x 720 movie frame (BGR, rows of 1920 pixels)
        // enlarged to 1920 x 1080 in rows as long, each 2 x 2 pixels a b / c d becoming 3 x 3 (per
        // byte, rounded down): a, (a + b) >> 1, b / (a + c) >> 1, (a + b + c + d) >> 2, (b + d) >> 1
        // / c, (c + d) >> 1, d. l[0] dst, l[1] src. It keeps a mask (0xFFFFFF, 0) and its count of
        // row pairs (360, down to 0) in the 12 bytes 0x30 before itself, and finds them with a call
        // to the next instruction: a routine that calls stays on the interpreter, 540 ms a frame
        // of its movies (the retrom-project fork found it too)
        RegisterNative("5CACF83E36A7430DE10BFB2C07321C6A72C6CC87", "movie 3:2", (vm, c, a) => vm.EnlargeMovie(c, a));

        // Re:Rem Plus / Maki Fes! START 8BBD0: f[0] = the 16 bytes at l[0] against those at l[1]
        // (repe cmpsb, signed bytes: -1, 0, 1); the compare 0294 sorts the montage table with
        // (81,301 entries in Re:Rem Plus, so about 1.5 million calls at start)
        RegisterNative("EE95B19696EABB2722809AF27EBEFAD9A6266667", "compare16", (vm, c, a) =>
        {
            int x = vm.NativeArg(a, 0), y = vm.NativeArg(a, 1), result = 0;
            for (int k = 0; k < 16; k++)
            {
                sbyte p = (sbyte)vm.ReadByte(x + k), q = (sbyte)vm.ReadByte(y + k);
                if (p != q)
                {
                    result = p > q ? 1 : -1;
                    break;
                }
            }
            vm.Write32(a.F, result);
        });

        // Oreimo START 79366 (Sena 797B4; MMX): dst = A' * w + B' * (257 - w) >> 8 byte by byte over 32-bit
        // pixels, w = rB * 257 / (rA + rB); A' takes B's colour where A's alpha is 0 (and B' A's).
        // l[0] dst, l[1] A, l[2] B, l[3..5] their row strides, l[6] width, l[7] height, l[8] rA, l[9] rB.
        // Ero-On!'s START 5E878 is other code that gives the same bytes (300 random cases on the
        // interpreter against 79366). Saimin Seikatsu START 7384A: a build that takes two pixels at
        // a time (and a lone first one to align the destination to 8 bytes), the same bytes
        // (Oshikake! Entremets 6A252: Saimin Seikatsu's build with other padding, 300 random cases)
        RegisterNative(["A4344EBEFD9887DE875827C5FC8F01C6DC49DEEF", "4A177932B7CDFCE9D2FBC516D15DCB24243F0A00",
                        "9B44AD3EA3AFD3BEE7FA87EF120DEC2088989FA9", "F4220D18813B1FBCD4BFE3D56FFECD202AA02DD8",
                        "90834B46E06DDF6F1A5B9C1A047BE31C57D4543E"], "blend32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pa = vm.NativeArg(a, 1), pb = vm.NativeArg(a, 2);
            int sd = vm.NativeArg(a, 3), sa = vm.NativeArg(a, 4), sb = vm.NativeArg(a, 5);
            int width = vm.NativeArg(a, 6), height = vm.NativeArg(a, 7);
            uint ra = (uint)vm.NativeArg(a, 8), rb = (uint)vm.NativeArg(a, 9);
            if (width == 0 || height == 0 || ra + rb == 0)
                return;
            uint w = (uint)((ulong)rb * 0x101 / (ra + rb)), w2 = 0x101 - w;
            using var verify = vm.VerifyRegion(c, a, dst, sd * (height - 1) + width * 4);
            int bytes = width * 4;
            byte[]? spareA = null, spareB = null;
            for (int y = 0; y < height; y++, dst += sd, pa += sa, pb += sb)
            {
                // the rows in place (copied when they share bytes with the row written)
                var rowA = vm.ReadView(pa, bytes, ref spareA, dst, bytes);
                var rowB = vm.ReadView(pb, bytes, ref spareB, dst, bytes);
                var output = vm.Bytes(dst, bytes);
                int done = Blend32Vectors(rowA, rowB, output, (ushort)w, (ushort)w2);
                for (int p = done; p < bytes; p += 4)
                {
                    bool aClear = rowA[p] == 0, bClear = rowB[p] == 0;
                    for (int k = 0; k < 4; k++)
                    {
                        uint va = aClear && k > 0 ? rowB[p + k] : rowA[p + k];
                        uint vb = bClear && k > 0 ? rowA[p + k] : rowB[p + k];
                        uint sum = (va * w + vb * w2) & 0xFFFF;
                        output[p + k] = (byte)Math.Min(255u, sum >> 8);
                    }
                }
            }
        });

        // Pure Love! (v2.47, MMX, the routine after xorstream): a rectangle of 32-bit pixels moved
        // by a fraction of a pixel, each byte the 2 x 2 source pixels from the one at the same
        // place with the weights (16 - fx)(16 - fy), fx(16 - fy), (16 - fx)fy, fx fy, >> 8 (16-bit
        // lanes: pmullw, paddw). l[0] dst, l[1] src, l[2] / l[3] their row strides, l[4] width,
        // l[5] height, l[6] fx, l[7] fy (sixteenths). Counts of 0 or less run as x86 code.
        // Saimin Seikatsu START 72C9E: a build with a loop of its own for each of fx and fy 0 or
        // not (a plain copy when both are 0), the same bytes
        // (Tenki Ane 67028 and Ryoumaden 682C8: Saimin Seikatsu's build with other padding)
        RegisterNative(["5763B8B12978519D193DA1B8FA85C2C96E97DB7D", "F88736CDB18021E599B041F6292C7AF13E8A3A62",
                        "3DE0BCE4BBB357845B1904CC42BB34A763AE9FA2"], "shift32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), src = vm.NativeArg(a, 1), sd = vm.NativeArg(a, 2), ss = vm.NativeArg(a, 3);
            int width = vm.NativeArg(a, 4), height = vm.NativeArg(a, 5), fx = vm.NativeArg(a, 6), fy = vm.NativeArg(a, 7);
            if (width <= 0 || height <= 0 || width > 0x1000000)
            {
                vm.RunX86(c, a);
                return;
            }
            uint w00 = (ushort)((16 - fx) * (16 - fy)), w01 = (ushort)(fx * (16 - fy));
            uint w10 = (ushort)((16 - fx) * fy), w11 = (ushort)(fx * fy);
            using var verify = vm.VerifyRegion(c, a, dst, sd * (height - 1) + width * 4);
            int bytes = width * 4;
            byte[]? spareA = null, spareB = null;
            for (int y = 0; y < height; y++, dst += sd, src += ss)
            {
                // the two source rows in place (copied when they share bytes with the row written)
                var top = vm.ReadView(src, bytes + 4, ref spareA, dst, bytes);
                var bottom = vm.ReadView(src + ss, bytes + 4, ref spareB, dst, bytes);
                var output = vm.Bytes(dst, bytes);
                int done = Shift32Vectors(top, bottom, output, (ushort)w00, (ushort)w01, (ushort)w10, (ushort)w11);
                for (int k = done; k < bytes; k++)
                    output[k] = (byte)((ushort)(top[k] * w00 + top[k + 4] * w01 + bottom[k] * w10 + bottom[k + 4] * w11) >> 8);
            }
        });

        // Oreimo START 76388 (Sena 767D4; MMX, 0x16157): copies a rectangle of a 32-bit picture to another
        // with positions in 1/16 pixels (bilinear weights at the fractions, partial coverage in
        // the alpha of the edge pixels). Written out in ScnVm.Subpixel32.cs.
        // l[0] dst, l[1] its row stride, l[2] / l[3] dst x / y, l[4] / l[5] width / height,
        // l[6] src, l[7] its stride, l[8] / l[9] src x / y (all 1/16 pixels). Oshikake! Entremets
        // START 67478: the same code with its arguments copied to the bottom of its stack frame
        // (300 random cases the same as its x86 code)
        RegisterNative(["D39944F06B961BEDC6A0F25C3C4F5A87D184E244", "FDDD8FF834069B7A80B9424B868B9D71F6BDD4E8",
                        "637AD9C121DB84FD693D46C61E4FF44814A8A317"], "subpixel32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int x = vm.NativeArg(a, 2), y = vm.NativeArg(a, 3), w = vm.NativeArg(a, 4), h = vm.NativeArg(a, 5);
            int length = x < 0 || y < 0 || w < 0 || h < 0 ? 0 : pitch * ((y + h) >> 4) + (((x + w) >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Subpixel32(dst, pitch, x, y, w, h, vm.NativeArg(a, 6), vm.NativeArg(a, 7), vm.NativeArg(a, 8), vm.NativeArg(a, 9)))
                throw vm.Error(c, "Embedded x86 routine (subpixel32): a rectangle under one pixel (the x86 code would not end)");
        });

        // Maki Fes! START 850F8, Re: Rem Plus 85C68 (Bitch Nee-chan C17B8, other bytes, 1,330 calls
        // the same as its x86 code; Gensou no Idea A4724, v2.49, Re: Rem Plus's instructions with
        // other padding): v2.50's build of the same copy - its loop over
        // the rows from two source rows draws one row fewer and the partly covered bottom row is
        // not drawn (ScnVm.Subpixel32, v250; 387 random cases the same as the x86 code; translated it
        // took 93 ms a call on a Galaxy S7). Arguments as above
        RegisterNative(["A7DB830A1F217956E69E27B70C2AA00DC6544167", "47305BC5708566203ED531C87A4B0B177FA9EC3D",
                        "2C8D9AB9900E63A477E3F11747B09773B312EFD1"], "subpixel32 v2.50", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int x = vm.NativeArg(a, 2), y = vm.NativeArg(a, 3), w = vm.NativeArg(a, 4), h = vm.NativeArg(a, 5);
            int length = x < 0 || y < 0 || w < 0 || h < 0 ? 0 : pitch * ((y + h) >> 4) + (((x + w) >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Subpixel32(dst, pitch, x, y, w, h, vm.NativeArg(a, 6), vm.NativeArg(a, 7), vm.NativeArg(a, 8), vm.NativeArg(a, 9), v250: true))
                throw vm.Error(c, "Embedded x86 routine (subpixel32): a rectangle under one pixel (the x86 code would not end)");
        });

        // Sis△Camp START C1E08 (Kyuuketsuki no Libra's C0668 but for the partly covered right
        // pixel; The Pillagers of Raillore 3D2C44, other padding, 495 random cases the same): every
        // row drawn, as v2.47's build draws them (ScnVm.Subpixel32, averageEdge; 609 calls and 392
        // random cases the same as its x86 code). Arguments as above
        RegisterNative(["5E66FE0CE791241C0CD6FE7991B5368C3CC00308", "60F3511CD794A57D2C8AFDC92BFC3D9822298A92"], "subpixel32 (Sis△Camp)", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int x = vm.NativeArg(a, 2), y = vm.NativeArg(a, 3), w = vm.NativeArg(a, 4), h = vm.NativeArg(a, 5);
            int length = x < 0 || y < 0 || w < 0 || h < 0 ? 0 : pitch * ((y + h) >> 4) + (((x + w) >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Subpixel32(dst, pitch, x, y, w, h, vm.NativeArg(a, 6), vm.NativeArg(a, 7), vm.NativeArg(a, 8), vm.NativeArg(a, 9),
                               averageEdge: true))
                throw vm.Error(c, "Embedded x86 routine (subpixel32): a rectangle under one pixel (the x86 code would not end)");
        });

        // The Pillagers of Raillore START 3D39F9: Sis△Camp's build but for the partly covered bottom
        // row from two source rows, which it does not draw (ScnVm.Subpixel32, averageEdge and
        // bottomTwo false; 495 random cases the same as its x86 code). Arguments as above
        RegisterNative("44E63699447A41599F15C8F84A9A5464F0C0E517", "subpixel32 (Raillore)", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int x = vm.NativeArg(a, 2), y = vm.NativeArg(a, 3), w = vm.NativeArg(a, 4), h = vm.NativeArg(a, 5);
            int length = x < 0 || y < 0 || w < 0 || h < 0 ? 0 : pitch * ((y + h) >> 4) + (((x + w) >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Subpixel32(dst, pitch, x, y, w, h, vm.NativeArg(a, 6), vm.NativeArg(a, 7), vm.NativeArg(a, 8), vm.NativeArg(a, 9),
                               averageEdge: true, bottomTwo: false))
                throw vm.Error(c, "Embedded x86 routine (subpixel32): a rectangle under one pixel (the x86 code would not end)");
        });

        // Oreimo START 77108 (Azu 6BBB8; Sena 77556 and the other v2.49 games; Re: Rem Plus 866A8,
        // Maki Fes! 85B38; Sis△Camp C375C, The Pillagers of Raillore 3D459A and Gensou no Idea
        // A5167, Re: Rem Plus's with other padding; MMX): the
        // enlarging case of the same copy, written out in
        // ScnVm.Enlarge32.cs (each build: 150 or more random cases the same as its x86 code; Re:
        // Rem Plus's 130 % zoom took 50 ms a frame translated, 4 ms as C#). Arguments as scale32's;
        // rectangles the C# version does not take run as x86 code (RunX86)
        RegisterNative(["67FD294324E188D2D3891314AB51537274147A92", "5F055480EAF613D53B5AAF6EE2475EA9FF247A76",
                        "E17C33CA39A48D249E621A1EB13D0FBE757B99D8", "F420A46FA68357CAF25DF581DD343F81250B5636",
                        "7F07033B27136BB4DD8136A878743AAE486A98B9", "3D545DD87ACBF3246E61ECA4D4FFEF7464931B44",
                        "F7817C5CFB9F8541961DD7DE03D0EC12EE3FF7A2"], "enlarge32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int right = vm.NativeArg(a, 4), bottom = vm.NativeArg(a, 5);
            int length = right < 0 || bottom < 0 ? 0 : pitch * ((bottom >> 4) + 1) + ((right >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Enlarge32(dst, pitch, vm.NativeArg(a, 2), vm.NativeArg(a, 3), right, bottom, vm.NativeArg(a, 6), vm.NativeArg(a, 7),
                              vm.NativeArg(a, 8), vm.NativeArg(a, 9), vm.NativeArg(a, 10), vm.NativeArg(a, 11)))
                vm.RunX86(c, a);
        });

        // Oreimo START 78380 (Sena 787CE, Re: Rem Plus 87920; MMX, 0x1632C): the scaling case of the same copy (source and
        // destination rectangles of different sizes, scaling down), with two work buffers.
        // Written out in ScnVm.Scale32.cs. l[0] dst, l[1] its stride, l[2..5]
        // dst left, top, right, bottom, l[6] src, l[7] its stride, l[8..11] src left, top, right,
        // bottom (1/16 pixels), l[12] / l[13] work buffers
        RegisterNative(["3481E54756B5B7C00408FD13CDD6C7A5F211DC97", "9122A668741F24CA756ABDBB886B20C41F54CB61",
                        "B4622533F3686687C2F5D363E992BE9B65E959EB"], "scale32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int right = vm.NativeArg(a, 4), bottom = vm.NativeArg(a, 5);
            int length = right < 0 || bottom < 0 ? 0 : pitch * ((bottom >> 4) + 1) + ((right >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Scale32(dst, pitch, vm.NativeArg(a, 2), vm.NativeArg(a, 3), right, bottom, vm.NativeArg(a, 6), vm.NativeArg(a, 7),
                            vm.NativeArg(a, 8), vm.NativeArg(a, 9), vm.NativeArg(a, 10), vm.NativeArg(a, 11)))
                throw vm.Error(c, "Embedded x86 routine (scale32): rectangles it cannot scale (the x86 code would not end)");
        });

        // Can Fes! START 73A40: scale32 but for three instructions (see ScnVm.Scale32.cs: the first
        // column's last source pixel), its tables in the work buffers l[12] (columns) and l[13]
        // (rows) as the x86 code leaves them
        RegisterNative("3A1DE43A021F4FED38650FE58BF37857FA1AEED5", "scale32 (Can Fes!)", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int dl = vm.NativeArg(a, 2), dt = vm.NativeArg(a, 3), right = vm.NativeArg(a, 4), bottom = vm.NativeArg(a, 5);
            int columnTable = vm.NativeArg(a, 12), rowTable = vm.NativeArg(a, 13);
            int length = right < 0 || bottom < 0 ? 0 : pitch * ((bottom >> 4) + 1) + ((right >> 4) + 1) * 4;
            using var verify = vm.VerifyRegions(c, a, (dst, length), (columnTable, ScaleEntryCount(dl, right) * 24),
                                                (rowTable, ScaleEntryCount(dt, bottom) * 24));
            if (!vm.Scale32(dst, pitch, dl, dt, right, bottom, vm.NativeArg(a, 6), vm.NativeArg(a, 7),
                            vm.NativeArg(a, 8), vm.NativeArg(a, 9), vm.NativeArg(a, 10), vm.NativeArg(a, 11), columnTable, rowTable, lastAlways: true))
                throw vm.Error(c, "Embedded x86 routine (scale32): rectangles it cannot scale (the x86 code would not end)");
        });

        // Oshikake! Entremets START 69420: Can Fes!'s code without its copy of the general loop for
        // a first column of 0x80 (see ScnVm.Scale32.cs, carryShared; 1,800 random cases the same as its
        // x86 code). Arguments as Can Fes!'s
        RegisterNative("4A0DB3210D8DF7083329F717514B2B61E42F791F", "scale32 (Entremets)", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int dl = vm.NativeArg(a, 2), dt = vm.NativeArg(a, 3), right = vm.NativeArg(a, 4), bottom = vm.NativeArg(a, 5);
            int columnTable = vm.NativeArg(a, 12), rowTable = vm.NativeArg(a, 13);
            int length = right < 0 || bottom < 0 ? 0 : pitch * ((bottom >> 4) + 1) + ((right >> 4) + 1) * 4;
            using var verify = vm.VerifyRegions(c, a, (dst, length), (columnTable, ScaleEntryCount(dl, right) * 24),
                                                (rowTable, ScaleEntryCount(dt, bottom) * 24));
            if (!vm.Scale32(dst, pitch, dl, dt, right, bottom, vm.NativeArg(a, 6), vm.NativeArg(a, 7), vm.NativeArg(a, 8), vm.NativeArg(a, 9),
                            vm.NativeArg(a, 10), vm.NativeArg(a, 11), columnTable, rowTable, lastAlways: true, carryShared: true))
                throw vm.Error(c, "Embedded x86 routine (scale32): rectangles it cannot scale (the x86 code would not end)");
        });

        // Bitch Nee-chan START C7C70 (Bitch Gakuen CA1E0; Ren'ai Saimin 8A480 the same code ending in
        // "ret 4"): scale32's SSE2 build, written out in ScnVm.Scale32Sse.cs (700 ms a call
        // translated, every frame behind the menus). Arguments as scale32's; cases the C# version
        // does not take run as x86 code
        RegisterNative(["A3DCAB9DFB6CC480BF9F3995AEC7212737E5EB95", "C1F86E973B6FCA437C503E634C490888735452BF"], "scale32 (SSE2 build)", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int right = vm.NativeArg(a, 4), bottom = vm.NativeArg(a, 5);
            int length = right < 0 || bottom < 0 ? 0 : pitch * ((bottom >> 4) + 1) + ((right >> 4) + 1) * 4;
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Scale32Sse(dst, pitch, vm.NativeArg(a, 2), vm.NativeArg(a, 3), right, bottom, vm.NativeArg(a, 6), vm.NativeArg(a, 7),
                               vm.NativeArg(a, 8), vm.NativeArg(a, 9), vm.NativeArg(a, 10), vm.NativeArg(a, 11)))
                vm.RunX86(c, a);
        });

        // Bitch Nee-chan START 9F5E6 (SSE2; Bitch Gakuen A1B46, Bitch Shimai A1712: the same code,
        // its two work buffers 4 bytes further on; Chuuni Hime no Teikoku 9406E, 8 bytes; Chiccha na
        // Hanayome 9764A, 20 bytes; Libra of the Vampire Princess B93E3, 27 bytes, its fan disc B90AF,
        // 31 bytes; The Pillagers of Raillore 3B0939, 21 bytes; Raillore no Ryakudatsusha's DL release
        // 332351): the blur of
        // ScnVm.Blur32.cs (15 s a call on the interpreter, which Shimai's would run on: its calls
        // keep X86Jit from it). l[0] dst, l[1] its stride, l[2] width, l[3] height, l[4] src,
        // l[5] its stride, l[6] / l[7] the radii across and down
        RegisterNative(["1276382986E6312B58F7F1B31302308A07B97B92", "CD7D21630A140CC934220F956BB41155BF171ACF",
                        "E4A694FDFEB6B98B6B486A905F1B3116D4C4DBA9", "1C6CA4B22558BD5DDE1CBD2C2D3FF11E3ED6D1DE",
                        "AD91701A1AAD2E04C4C45F84178FDADBBB22B95D", "C2A3BC695326D0A369634C6A4922F01C4E93C14C",
                        "1D845BAE4B226F73879EBDE7E29E9CF94319678E", "CD2ED8094324FB68177405BE5E26B10DFF344877"], "blur32", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), stride = vm.NativeArg(a, 1), w = vm.NativeArg(a, 2), h = vm.NativeArg(a, 3);
            using var verify = vm.VerifyRegion(c, a, dst, w <= 0 || h <= 0 ? 0 : stride * (h - 1) + w * 4);
            if (!vm.Blur32(dst, stride, w, h, vm.NativeArg(a, 4), vm.NativeArg(a, 5), vm.NativeArg(a, 6), vm.NativeArg(a, 7)))
                vm.RunX86(c, a);
        });

        // Oreimo START 796E5 (Sena 79B33; MMX, the rule fade of 0x16EB3): dst = S with its alpha byte made
        // from the rule mask M (the mask's top byte m, or 255 - m when dir is set): m <= imin
        // gives 0, m >= imax keeps S's alpha s, between them ((m - imin') * q in 16 bits, signed)
        // * s >> 15 with q = 0x8080 / (imax - imin + 1) and imin' = max(imin - 1, 0) (imin 0: 0).
        // Comparisons are signed 16-bit (pcmpgtw). l[0] dst, l[1] S, l[2] M, l[3..5] their row
        // strides, l[6] width, l[7] height, l[8] imax, l[9] imin, l[10] dir
        // Re: Rem Plus 88C84 and Maki Fes! 88114 are the same instructions (padding and ret apart)
        RegisterNative(["42BE6C919F9A6508C03AAA5B66020C3951CC7C05", "5D646499AC90624AAED39ACAC0A3AD67B53C2A81",
                        "60E811498D402206EC8562EE495A115C4A828B79"], "rulealpha", (vm, c, a) => vm.RuleAlpha(c, a, vm.NativeArg(a, 10) != 0));
        // Can Fes! START 74D95: the same without dir (ten arguments, the mask never inverted)
        RegisterNative("8100FD05AC66CFA023418D590A8F2FA1C8B678D1", "rulealpha", (vm, c, a) => vm.RuleAlpha(c, a, invert: false));

        // Ero-On! START 5E2D6 (MMX, the scaling-down case of 0x14CC0): the first v2.49 build's
        // own way of Oreimo's scale32, written out in ScnVm.Scale16.cs. l[0] dst, l[1] its stride,
        // l[2..5] dst left, top, right, bottom, l[6] src, l[7] its stride, l[8..11] src left, top,
        // right, bottom (1/16 pixels), l[12] / l[13] the column / row weights, l[14] / l[15] the
        // column / row entries (24 bytes each). The x86 code makes the row entries before the
        // column tables: where those run into them, it runs as x86 code instead. Saimin Seikatsu
        // (v2.47) START 732A8 is another build of it, the same bytes; Niwaka Ane's START 5D793, other
        // padding, ending in "ret 4"
        RegisterNative(["31DAD459219DC78270C7147720CA1959DFEA5AFB", "28E03A81F50DA1148767337586B04780E33409B6",
                        "021A108AD93383E4DFF119DBD1AC39B5083ECE8B"], "scale16", (vm, c, a) =>
        {
            int dst = vm.NativeArg(a, 0), pitch = vm.NativeArg(a, 1);
            int dl = vm.NativeArg(a, 2), dt = vm.NativeArg(a, 3), dr = vm.NativeArg(a, 4), db = vm.NativeArg(a, 5);
            int sl = vm.NativeArg(a, 8), sr = vm.NativeArg(a, 10);
            long columns = (uint)(dr - dl) >> 4, rows = (uint)(db - dt) >> 4;
            long colWeights = vm.NativeArg(a, 12), colEntries = vm.NativeArg(a, 14), rowEntries = vm.NativeArg(a, 15);
            long rowEnd = rowEntries + rows * 24;
            bool Overlaps(long from, long length) => from < rowEnd && rowEntries < from + length;
            if (Overlaps(colWeights, ((long)(uint)(dr - dl) + 1) * 8) || Overlaps(colEntries, columns * 24))
            {
                vm.RunX86(c, a);
                return;
            }
            int length = rows == 0 || columns == 0 ? 0 : (int)(pitch * (((uint)dt >> 4) + rows - 1) + (((uint)dl >> 4) + columns) * 4);
            using var verify = vm.VerifyRegion(c, a, dst, length);
            if (!vm.Scale16(dst, pitch, dl, dt, dr, db, vm.NativeArg(a, 6), vm.NativeArg(a, 7), sl, vm.NativeArg(a, 9), sr, vm.NativeArg(a, 11)))
                throw vm.Error(c, "Embedded x86 routine (scale16): rectangles it cannot scale (the x86 code would not end)");
        });

        // Ero-On! START 5DFA5 (MMX, the enlarging case of 0x14BCE), written out in
        // ScnVm.Enlarge16.cs. l[0] dst, l[1] its stride, l[2..5] dst left, top, right, bottom,
        // l[6] src, l[7] its stride, l[8..11] src left, top, right, bottom (1/16 pixels), l[12] the
        // weight table. Rectangles it does not enlarge run as x86 code. Saimin Seikatsu (v2.47)
        // START 72F77 is another build of it, the same bytes; Ran→Sem's (v2.47) START 9C8AA, Boku Igai
        // no Otoko o Shiranai Kanojo's (v2.49) 6BDFE, Tanetsuke Mura's (v2.48) E89B3 and Danchi Wife's
        // (v2.47) 9887B, other padding
        RegisterNative(["27A535558D763B2B8F0008F2476F0FA14EB45AAB", "1C0B5DBD306E520A9EB62FA41DF3484C397A4C39", "6B79C9AED739257AEF9BAB0178FF39FFCC84D3E2",
                        "B36E81F1360892F4CD8E7B6FE2C8AA0765B2FF23", "91176C1C026354F51ED12B93A2BB29146DD8F02D",
                        "9DFA1CCFC1A847CDC5187D8F50D2C764D14068DC", "7D3557134327F511D131356BAA8B0659C3FA3245"], "enlarge16",
                       (vm, c, a) => vm.Enlarge16Native(c, a, 257, opaque: false));
        // Hana to Otome ni Shukufuku o Royal Bouquet START 4D062 (v2.47): the same but for its weight
        // table, i * 256 / sW, and the first byte of each pixel it mixes, made FF (por with 0xFF
        // after packuswb); the pixels it copies keep theirs. Arguments as above. Imouto Smile START
        // 6DB16 (v2.47), other padding; Gakushoku no Oba-san The Motion 60A42, ending in "ret";
        // Niwaka Ane's START 5D437, other padding
        RegisterNative(["D6BC2828FE749484BEC89684F01FD4469FF9BA0C", "0169B9BC91EFAFDFFF4DD7F9D7796D093E121ED9",
                        "AF7B6BFFD4E08A2B87186278BDAEE944BE215278", "B5745F19F56244981D895C895BC7568D668802F7"], "enlarge16 (opaque)",
                       (vm, c, a) => vm.Enlarge16Native(c, a, 256, opaque: true));
        // Nakadashi Trilogy's Miko Dashi START 64396 (v2.47): that weight table, nothing made opaque
        RegisterNative("39773A9714C8846EA6402C83B201C0FEA2A58775", "enlarge16", (vm, c, a) => vm.Enlarge16Native(c, a, 256, opaque: false));
        // Miko Dashi START 646B8 (MMX): the scaling-down case beside it, written out in ScnVm.ScaleArea.cs
        RegisterNative("50C6BCDFA745FC3B3FC7F4785C7C2BC691D7893B", "scale area", (vm, c, a) => vm.ScaleArea(c, a, opaque: false));
        // Pure Love! 5A163 and Iyashinbo The Motion 5FBF3 (the same bytes), Gakushoku no Oba-san The
        // Motion 60DA1: the same, each pixel's first byte made FF
        RegisterNative(["DE002226CC93F6BF1FDCC5650EA61E0CE00339C7", "3E60D8F60F11B9D53570CAA6049A3FD0D66955B1"], "scale area (opaque)",
                       (vm, c, a) => vm.ScaleArea(c, a, opaque: true));
    }

    /// <summary>enlarge16's arguments (RegisterNativeKernels) checked, its rectangles enlarged.</summary>
    /// <summary>
    /// blend32's rows four pixels at a time: a pixel whose first byte is 0 lends the other picture
    /// its last three bytes, then each byte (va w + vb w2) in 16-bit lanes (the sum's low 16 bits,
    /// as the scalar code's &amp; 0xFFFF) >> 8, which is at most 255 (the scalar Math.Min changes
    /// nothing). The bytes done, a multiple of 16.
    /// </summary>
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveOptimization)]
    private static int Blend32Vectors(ReadOnlySpan<byte> rowA, ReadOnlySpan<byte> rowB, Span<byte> output, ushort w, ushort w2)
    {
        if (!Vector128.IsHardwareAccelerated)
            return 0;
        var low = Vector128.Create(0xFFu);
        var upper = Vector128.Create(0xFFFFFF00u);
        var wa = Vector128.Create(w);
        var wb = Vector128.Create(w2);
        int p = 0;
        for (; p + 16 <= output.Length; p += 16)
        {
            var a = Vector128.Create(rowA.Slice(p, 16));
            var b = Vector128.Create(rowB.Slice(p, 16));
            var aClear = (Vector128.Equals(a.AsUInt32() & low, Vector128<uint>.Zero) & upper).AsByte();
            var bClear = (Vector128.Equals(b.AsUInt32() & low, Vector128<uint>.Zero) & upper).AsByte();
            var va = Vector128.ConditionalSelect(aClear, b, a);
            var vb = Vector128.ConditionalSelect(bClear, a, b);
            var (aLow, aHigh) = Vector128.Widen(va);
            var (bLow, bHigh) = Vector128.Widen(vb);
            var sumLow = Vector128.ShiftRightLogical(aLow * wa + bLow * wb, 8);
            var sumHigh = Vector128.ShiftRightLogical(aHigh * wa + bHigh * wb, 8);
            Vector128.Narrow(sumLow, sumHigh).CopyTo(output.Slice(p, 16));
        }
        return p;
    }

    /// <summary>
    /// shift32's rows 16 bytes at a time: each byte the four weighted bytes (the pixel's, the next
    /// one's, and the same two of the row below) summed in 16-bit lanes (the sum's low 16 bits, as
    /// the scalar (ushort)) >> 8. The rows are read 4 bytes past the output. The bytes done.
    /// </summary>
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveOptimization)]
    private static int Shift32Vectors(ReadOnlySpan<byte> top, ReadOnlySpan<byte> bottom, Span<byte> output, ushort w00, ushort w01, ushort w10, ushort w11)
    {
        if (!Vector128.IsHardwareAccelerated)
            return 0;
        Vector128<ushort> v00 = Vector128.Create(w00), v01 = Vector128.Create(w01), v10 = Vector128.Create(w10), v11 = Vector128.Create(w11);
        int k = 0;
        for (; k + 16 <= output.Length && k + 20 <= top.Length && k + 20 <= bottom.Length; k += 16)
        {
            var (a0, a1) = Vector128.Widen(Vector128.Create(top.Slice(k, 16)));
            var (b0, b1) = Vector128.Widen(Vector128.Create(top.Slice(k + 4, 16)));
            var (c0, c1) = Vector128.Widen(Vector128.Create(bottom.Slice(k, 16)));
            var (d0, d1) = Vector128.Widen(Vector128.Create(bottom.Slice(k + 4, 16)));
            var low = Vector128.ShiftRightLogical(a0 * v00 + b0 * v01 + c0 * v10 + d0 * v11, 8);
            var high = Vector128.ShiftRightLogical(a1 * v00 + b1 * v01 + c1 * v10 + d1 * v11, 8);
            Vector128.Narrow(low, high).CopyTo(output.Slice(k, 16));
        }
        return k;
    }

    private void Enlarge16Native(ScnContext c, ScnNativeArgs a, int scale, bool opaque)
    {
        int dst = NativeArg(a, 0), pitch = NativeArg(a, 1);
        int dl = NativeArg(a, 2), dt = NativeArg(a, 3), dr = NativeArg(a, 4), db = NativeArg(a, 5);
        long columns = (uint)(dr - dl) >> 4, rows = (uint)(db - dt) >> 4;
        int sl = NativeArg(a, 8), st = NativeArg(a, 9), sr = NativeArg(a, 10), sb = NativeArg(a, 11);
        if (sr - sl < 0 || sb - st < 0 || dr - dl < sr - sl || db - dt < sb - st)
        {
            RunX86(c, a);
            return;
        }
        int length = rows == 0 || columns == 0 ? 0 : (int)(pitch * (((uint)dt >> 4) + rows - 1) + (((uint)dl >> 4) + columns) * 4);
        using var verify = VerifyRegion(c, a, dst, length);
        if (!Enlarge16(dst, pitch, dl, dt, dr, db, NativeArg(a, 6), NativeArg(a, 7), sl, st, sr, sb, NativeArg(a, 12), scale, opaque))
            throw Error(c, "Embedded x86 routine (enlarge16): rectangles too large");
    }

    /// <summary>The rule fade's alpha (rulealpha, see RegisterNativeKernels); the mask's byte is 255 - m when <paramref name="invert"/>.</summary>
    private void RuleAlpha(ScnContext c, ScnNativeArgs a, bool invert)
    {
        int dst = NativeArg(a, 0), ps = NativeArg(a, 1), pm = NativeArg(a, 2);
        int sd = NativeArg(a, 3), ss = NativeArg(a, 4), sm = NativeArg(a, 5);
        int width = NativeArg(a, 6), height = NativeArg(a, 7);
        int imax = NativeArg(a, 8), imin = NativeArg(a, 9);
        if (width == 0 || height == 0)
            return;
        uint divisor = (uint)(imax - imin + 1);
        if (divisor == 0)
            throw Error(c, "Embedded x86 routine (rule alpha): division by zero");
        ushort q = (ushort)(0x8080u / divisor);
        ushort bias = (ushort)(imin == 0 ? 0 : imin - 1);
        short max = (short)imax, min = (short)imin;
        using var verify = VerifyRegion(c, a, dst, sd * (height - 1) + width * 4);
        int bytes = width * 4;
        byte[]? spareS = null, spareM = null;
        for (int y = 0; y < height; y++, dst += sd, ps += ss, pm += sm)
        {
            // S's row into the destination row, then its alpha bytes from the mask (the rows
            // in place; copied when they share bytes with the row written)
            var rowS = ReadView(ps, bytes, ref spareS, dst, bytes);
            var rowM = ReadView(pm, bytes, ref spareM, dst, bytes);
            var output = Bytes(dst, bytes);
            rowS.CopyTo(output);
            for (int p = RuleAlphaVectors(rowS, rowM, output, invert, max, min, bias, q); p < bytes; p += 4)
            {
                short m = (short)(invert ? 255 - rowM[p + 3] : rowM[p + 3]);
                bool belowMax = max > m, inside = belowMax && m > min;
                int s = rowS[p];
                ushort w = inside ? (ushort)(m - bias) : (ushort)0;
                int product = (short)(ushort)(w * q) * s;
                uint v = (uint)product >> 15;
                output[p] = (byte)(v | (belowMax ? 0u : (uint)s));
            }
        }
    }

    /// <summary>
    /// RuleAlpha's pixels four at a time, in 32-bit lanes, step for step as the scalar code: m the
    /// mask's last byte (255 - it inverted), compared signed with max and min; w = m - bias inside
    /// (16 bits), (short)(w q) * s, >> 15 as unsigned, ORed with s at or over max; the first byte
    /// alone written (the row is S's already). The bytes done, a multiple of 16.
    /// </summary>
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveOptimization)]
    private static int RuleAlphaVectors(ReadOnlySpan<byte> rowS, ReadOnlySpan<byte> rowM, Span<byte> output, bool invert, short max, short min, ushort bias, ushort q)
    {
        if (!Vector128.IsHardwareAccelerated)
            return 0;
        var low = Vector128.Create(0xFF);
        Vector128<int> maxV = Vector128.Create((int)max), minV = Vector128.Create((int)min), biasV = Vector128.Create((int)bias), qV = Vector128.Create((int)q);
        int p = 0;
        for (; p + 16 <= output.Length; p += 16)
        {
            var sPixels = Vector128.Create(rowS.Slice(p, 16)).AsInt32();
            var m = Vector128.ShiftRightLogical(Vector128.Create(rowM.Slice(p, 16)).AsInt32(), 24);
            if (invert)
                m = low - m;
            var belowMax = Vector128.GreaterThan(maxV, m);
            var inside = belowMax & Vector128.GreaterThan(m, minV);
            var w = (m - biasV) & Vector128.Create(0xFFFF) & inside;
            var t = Vector128.ShiftRightArithmetic(Vector128.ShiftLeft(w * qV, 16), 16);
            var s = sPixels & low;
            var v = Vector128.ShiftRightLogical(t * s, 15);
            var first = (v | Vector128.AndNot(s, belowMax)) & low;
            ((sPixels & Vector128.Create(~0xFF)) | first).AsByte().CopyTo(output.Slice(p, 16));
        }
        return p;
    }

    /// <summary>The 3:2 movie enlargement of Sorcery Jokers (RegisterNativeKernels): rows of pairs on all cores.</summary>
    private void EnlargeMovie(ScnContext c, ScnNativeArgs a)
    {
        const int Pitch = 1920 * 3, PairRows = 360, Pairs = 640;
        int dst = NativeArg(a, 0), src = NativeArg(a, 1), scratch = m_nativeTarget - 0x30;
        const int SrcBytes = Pitch * (2 * PairRows - 1) + Pairs * 6, DstBytes = Pitch * 3 * PairRows;
        if (!IsContiguous(src, SrcBytes) || !IsContiguous(dst, DstBytes) || !Apart((uint)src, SrcBytes, (uint)dst, DstBytes)
            || !Apart((uint)scratch, 12, (uint)src, SrcBytes) || !Apart((uint)scratch, 12, (uint)dst, DstBytes))
        {
            RunX86(c, a);
            return;
        }
        using var verify = VerifyRegions(c, a, (dst, DstBytes), (scratch, 12));
        ParallelRows.For(PairRows, (long)1920 * 1080, (first, last) =>
        {
            for (int y = first; y < last; y++)
            {
                ReadOnlySpan<byte> top = Bytes(src + 2 * y * Pitch, Pairs * 6);
                ReadOnlySpan<byte> bottom = Bytes(src + (2 * y + 1) * Pitch, Pairs * 6);
                var r0 = Bytes(dst + 3 * y * Pitch, Pitch);
                var r1 = Bytes(dst + (3 * y + 1) * Pitch, Pitch);
                var r2 = Bytes(dst + (3 * y + 2) * Pitch, Pitch);
                for (int i = 0, o = 0; i < Pairs * 6; i += 6, o += 9)
                    for (int k = 0; k < 3; k++)
                    {
                        int pa = top[i + k], pb = top[i + 3 + k], pc = bottom[i + k], pd = bottom[i + 3 + k];
                        r0[o + k] = (byte)pa;
                        r0[o + 3 + k] = (byte)((pa + pb) >> 1);
                        r0[o + 6 + k] = (byte)pb;
                        r1[o + k] = (byte)((pa + pc) >> 1);
                        r1[o + 3 + k] = (byte)((pa + pb + pc + pd) >> 2);
                        r1[o + 6 + k] = (byte)((pb + pd) >> 1);
                        r2[o + k] = (byte)pc;
                        r2[o + 3 + k] = (byte)((pc + pd) >> 1);
                        r2[o + 6 + k] = (byte)pd;
                    }
            }
        });
        Write32(scratch, 0xFFFFFF);
        Write32(scratch + 4, 0);
        Write32(scratch + 8, 0);
    }
}
