# Third-party notices

OpenShiina is free software under the GNU General Public License, version 3 or (at your option)
any later version; see [LICENSE](LICENSE). Some of its code is ported from, or follows, works
under the MIT License, whose notices are kept here as that license asks. Those parts are
distributed as part of OpenShiina under the GPL; their own terms still apply to the originals.

## Code ported into OpenShiina (MIT License)

| Work | Copyright | Used in |
|---|---|---|
| [GARbro](https://github.com/morkt/GARbro) | Copyright (c) 2014-2020 morkt | Archive formats and encryption schemes (`src/OpenShiina.Core/Archives`, `native/src/archives`, the scheme data) |
| [WPF](https://github.com/dotnet/wpf) `bezier.cpp` | Copyright (c) .NET Foundation and Contributors | The Bézier flattener of the ellipses (`native/src/platform/DibShapes.cpp`) |
| [FidelityFX FSR](https://github.com/GPUOpen-Effects/FidelityFX-FSR) `ffx_fsr1.h` | Copyright (c) 2021 Advanced Micro Devices, Inc. | The FSR 1 upscaler (`src/OpenShiina.App/Upscalers.cs`, `native/player/shaders`) |
| [Anime4K](https://github.com/bloc97/Anime4K) Upscale CNN x2 (S) | Copyright (c) 2019-2021 bloc97 | The Anime4K upscaler (`src/OpenShiina.App/Upscalers.cs`) |

Each of them is under these terms (with its own copyright line above):

```
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Code ported into OpenShiina (GNU LGPL 2.1 or later)

| Work | Copyright | Used in |
|---|---|---|
| [FFmpeg](https://ffmpeg.org) libavcodec (vc1*.c, vc1dsp.c, msmpeg4_vc1_data.c, wmv2data.c, wma.c, wmadec.c, wmaprodec.c, their tables, mdct_template.c) and libavformat (asfdec_f.c) | Copyright (c) the FFmpeg developers (among them Konstantin Shishkov, Mashiat Sarker Shakkhar, Michael Niedermayer, Fabrice Bellard, Sascha Sommer) | The Windows Media movies: ASF (`AsfFile`), VC-1 / WMV3 video (`Vc1Video*`, `Vc1Tables.h`, `VlcTable`), WMA and WMA Pro sound (`WmaAudio`, `WmaProAudio`, `WmaTables.h`, `Mdct`), all in `native/src/formats` |

FFmpeg is free software under the GNU Lesser General Public License, version 2.1 or (at your
option) any later version. Section 3 of that license lets a copy be put under the GNU General
Public License instead, which these ported parts are, as part of OpenShiina (GPL version 3 or
later). The original sources are at https://git.ffmpeg.org/ffmpeg.git (release n7.1).

## Code ported into OpenShiina (WDL license)

`native/src/audio/WdlResampler` is Cockos WDL's resampler, by way of NAudio's C# port of it, changed
into C++ again with only what OpenShiina uses:

```
Copyright (C) 2005 and later Cockos Incorporated

This software is provided 'as-is', without any express or implied warranty. In no event will the
authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial
applications, and to alter it and redistribute it freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not claim that you wrote the
   original software. If you use this software in a product, an acknowledgment in the product
   documentation would be appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be misrepresented as being
   the original software.
3. This notice may not be removed or altered from any source distribution.
```

## Libraries the programs ship with

Each under its own license, all of which allow it to be used by GPLv3 software:

| Library | License |
|---|---|
| [Avalonia](https://github.com/AvaloniaUI/Avalonia) | MIT |
| [SkiaSharp](https://github.com/mono/SkiaSharp) | MIT (Skia: BSD-3-Clause) |
| [SDL3](https://github.com/libsdl-org/SDL) through [SDL3-CS](https://github.com/ppy/SDL3-CS) | zlib, MIT |
| [NAudio](https://github.com/naudio/NAudio) | MIT |
| [NLayer](https://github.com/naudio/NLayer) | MIT |
| [NVorbis](https://github.com/NVorbis/NVorbis) | MIT |
| [Iced](https://github.com/icedland/iced) | MIT |
| [.NET](https://github.com/dotnet/runtime) | MIT |
| [Cinzel](https://github.com/NDISCOVER/Cinzel) (the wordmark's font) | SIL OFL 1.1 (`src/OpenShiina.App/Resources/Fonts/Cinzel-OFL.txt`) |

The C++ core (`native`, in every player) includes the first four in `native/third_party`, each with
its license there; the Switch build links the others:

| Library | License |
|---|---|
| [JSON for Modern C++](https://github.com/nlohmann/json) 3.12.0 (Copyright (c) 2013-2025 Niels Lohmann) | MIT |
| [miniz](https://github.com/richgel999/miniz) 3.1.2 (Copyright 2013-2014 RAD Game Tools and Valve Software, 2010-2014 Rich Geldreich and Tenacious Software LLC) | MIT |
| [stb_vorbis](https://github.com/nothings/stb) (Sean Barrett) | MIT or public domain |
| [minimp3](https://github.com/lieff/minimp3) | CC0 1.0 |
| [libnx](https://github.com/switchbrew/libnx) | ISC |
| [deko3d](https://github.com/devkitPro/deko3d) | zlib |
| [SDL2](https://github.com/libsdl-org/SDL) | zlib |
| [FreeType](https://freetype.org) | FreeType License (FTL) or GPLv2 |
