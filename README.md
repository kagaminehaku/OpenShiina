<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logo/wordmark-dark.svg">
    <img src="docs/logo/wordmark-light.svg" alt="OpenShiina" width="460">
  </picture>
</p>

<p align="center">
  An unofficial, open-source player for visual novels made with the <strong>ShiinaRio (椎名里緒)</strong> engine.<br>
  Runs the games' original files and SCN scripts directly — no Windows compatibility layer or emulator.
</p>

<p align="center">
  <a href="https://github.com/kagaminehaku/OpenShiina/releases">Releases</a> ·
  <a href="docs/compatibility.md">Compatibility (164 games)</a> ·
  <a href="docs/player.md">Player Guide</a> ·
  <a href="docs/tools.md">Tools &amp; Translations</a> ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

<p align="center">
  <img src="docs/images/home.png" alt="OpenShiina home screen" width="840">
</p>

- **Cross-platform:** Windows (x64, ARM64), macOS (Apple Silicon, Intel), Linux, Android, and [Nintendo Switch](docs/switch.md) — powered by a shared C++ engine core (`native/`).
- **Original behaviour:** executes the games' own SCN bytecode, with the x86 routines embedded in it as C++ versions that give the same bytes, keeping original menus, effects, saves, and settings.
- **Broad compatibility:** **164 games (169 releases)** play through across engine versions **2.02–2.50** ([full list](docs/compatibility.md)).
- **Non-destructive translations:** picks up [shared translations](shared-translations) (92 titles in Vietnamese, 86 in English) and a game's own `translation/` folder, without modifying game files. Chinese releases and translations in Big5 or GBK are read as they are.

> OpenShiina contains no game data — you need your own copy of the game. Status: early development (see [CHANGELOG.md](CHANGELOG.md) and [docs/todo.md](docs/todo.md)).

## Install

Download prebuilt packages for all platforms (including Android `.apk` and Switch `.nro`/`.nsp`) from [Releases](https://github.com/kagaminehaku/OpenShiina/releases), or install from a terminal:

- **macOS & Linux** (add `| sh -s -- --tools` for OpenShiina Tools, `--uninstall` to remove):
  ```sh
  curl -fsSL https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.sh | sh
  ```
- **Debian / Ubuntu (`.deb`):**
  ```sh
  sudo apt install ./OpenShiina-<version>-linux-x64.deb
  ```
- **Windows (PowerShell)** (pass `-Tools` for OpenShiina Tools, `-Uninstall` to remove):
  ```powershell
  irm https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.ps1 | iex
  ```

## Quick Start

1. Open **OpenShiina** and click **Add games…**, then pick a game folder (containing its `.exe` and `.WAR` files) or a parent folder with several games.
2. Select a game and click **Play**.
3. Quit the game to return to the library.

| Platform | Saves & Settings | Notes |
|---|---|---|
| **Windows** | `%AppData%\OpenShiina` | Keyboard, mouse, game controllers |
| **macOS** | `~/Library/Application Support/OpenShiina` | The first manual download may need *Privacy & Security → Open Anyway*; no GPU mode yet |
| **Linux** | `~/.config/OpenShiina` | Install a Japanese font (`fonts-noto-cjk` or `fonts-ipafont`) |
| **Android** | App storage (backed up with phone) | Tap to click, two-finger scroll for wheel/backlog, side action bar |
| **Switch** | `sdmc:/OpenShiina` | Homebrew `.nro` / `.nsp` — see [docs/switch.md](docs/switch.md) |

Full controls, graphics settings (sharp scaling, FSR 1, Anime4K, GPU mode), logs, and environment variables: **[docs/player.md](docs/player.md)**.

## Screenshots

| | |
|---|---|
| ![Maki Fes! running at 60 fps](docs/images/game-maki-fes.png) | ![Graphics settings](docs/images/settings.png) |
| *Maki Fes!* (GRAND†CROSS, 2014) at 60 fps | Settings |
| ![Android home screen](docs/images/android-home.png) | ![Maki Fes! on Android](docs/images/android-maki-fes.png) |
| Android (Galaxy S7) | *Maki Fes!* on Android at 60 fps |

<details>
<summary>Themes (Shiina, Parchment, Graphite)</summary>

| | | |
|---|---|---|
| ![Shiina theme](docs/images/home.png) | ![Parchment theme](docs/images/theme-parchment.png) | ![Graphite theme](docs/images/theme-graphite.png) |
| Shiina (default) | Parchment | Graphite |

Also: White, and *As the system* (White or Graphite, as the system's colours are light or dark).

</details>

## OpenShiina Tools & Translations

**OpenShiina Tools** (the successor to [GrandCrossExtractor](https://github.com/kagaminehaku/GrandCrossExtractor)) inspects game archives and creates translations — see the full illustrated guide in **[docs/tools.md](docs/tools.md)**.

- **Browse & Extract:** view `.WAR` archives and `.S25` sprites frame by frame, play audio, read scripts, and export converted files (`S25`/`MI4` → PNG, `OGV` → OGG, `PAD` → WAV, plus **Compose layers**).
- **Repack:** rebuild modified files and PNG frames into validated WARC 1.7 archives.
- **Translate:** export scenario text to plain UTF-8 TSV tables in `<game>/translation/`, edit line by line, and test live with **▶ Play** or **▶ Play from here**. Share translations by sharing just the `translation` folder.

| | |
|---|---|
| ![OpenShiina Tools Archives tab](docs/images/tools-archives.png) | ![Translation tab and live preview](docs/images/tools-translation-play.png) |
| Archives & sprite preview | Live translated playback |

## Building

Requires the [.NET 10 SDK](https://dotnet.microsoft.com/download/dotnet/10.0) (and CMake + Ninja + a C++20 compiler to build the C++ engine library in `native/`):

```sh
# Build the C++ engine library (build-linux on Linux, build-macos on macOS, build-mingw on Windows)
cmake -S native -B native/build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build-macos --target openshiina_engine

# Build Desktop player and OpenShiina Tools
dotnet build src/OpenShiina.Desktop -c Release
dotnet build src/OpenShiina.Tools -c Release
```

<details>
<summary>Project layout, Android & Switch builds</summary>

- `native/` — shared C++20 engine core (`openshiina_engine` library) and Nintendo Switch player (`native/build-switch.sh`).
- `src/OpenShiina.App` — shared [Avalonia](https://avaloniaui.net) UI (Windows, macOS, Linux, Android; iOS planned).
- `src/OpenShiina.Desktop` — desktop entry point (`bin/Release/OpenShiina.Desktop/OpenShiina`).
- `src/OpenShiina.Tools` — OpenShiina Tools (`bin/Release/OpenShiina.Tools/OpenShiinaTools`).
- `src/OpenShiina.Android` — Android player (`dotnet workload install android`, then `dotnet build src/OpenShiina.Android -c Release`).
- `src/OpenShiina.Native` / `src/OpenShiina.Core` — C++ interop, and the players' own parts (library, archives, settings, translations).
- The C# engine the players ran before the C++ core is kept on the branch [`legacy-csharp-engine`](../../tree/legacy-csharp-engine).

Pushing a `v*` tag triggers [`.github/workflows/release.yml`](.github/workflows/release.yml) to build and publish packages for Windows, macOS, Linux (`.tar.gz` & `.deb`), Android, and Switch.

</details>

## Documentation

| Document | Contents |
|---|---|
| [docs/compatibility.md](docs/compatibility.md) | Tested games, engine versions, and platform notes |
| [docs/player.md](docs/player.md) | Controls, settings, saves, logs, environment variables |
| [docs/tools.md](docs/tools.md) | Extracting, repacking, and translating games |
| [docs/switch.md](docs/switch.md) | Nintendo Switch homebrew build and usage |
| [docs/engine-notes.md](docs/engine-notes.md) | ShiinaRio archives, formats, SCN bytecode, and screen specs |
| [docs/adding-a-game.md](docs/adding-a-game.md) | Adding and verifying support for a new game |
| [native/README.md](native/README.md) | The C++ engine core: its parts, its C API, building and checking it |
| [docs/todo.md](docs/todo.md) | Planned features and open work |

<details>
<summary>Developer tools & test harnesses</summary>

- `tools/ScnTools` — archive checks (`arccheck`, `datefind`, `files` / `extract`), opcode tables (`opscan`) and shared translations (`fingerprint`).
- `tools/LogoGen` — regenerates SVGs, PNGs, `.ico`, `.icns`, and Android icons (`dotnet run --project tools/LogoGen`).
- `tools/SchemeImport` — imports ShiinaRio schemes from GARbro `Formats.dat` into `Formats.Json`.
- `native/tools` — the C++ core's checks: `scnboot` (headless scenario runner), `kernelcheck`, `arcdump` and others ([native/README.md](native/README.md#tools)); `tests/sweep.ps1` / `tests/newgame.ps1` run full-game sweeps with `scnboot`.

</details>

## Credits & License

OpenShiina builds on [GARbro](https://github.com/morkt/GARbro) / GARbro-Mod (archive formats & schemes), [FFmpeg](https://ffmpeg.org) (WMV3/WMA decoders), [WPF](https://github.com/dotnet/wpf) (`bezier.cpp`), [FidelityFX FSR](https://github.com/GPUOpen-Effects/FidelityFX-FSR), [Anime4K](https://github.com/bloc97/Anime4K), [Avalonia](https://avaloniaui.net), [SkiaSharp](https://github.com/mono/SkiaSharp), [SDL3](https://libsdl.org) ([SDL3-CS](https://github.com/ppy/SDL3-CS)), [NAudio](https://github.com/naudio/NAudio) / [NVorbis](https://github.com/NVorbis/NVorbis), [stb_vorbis](https://github.com/nothings/stb), [minimp3](https://github.com/lieff/minimp3), [miniz](https://github.com/richgel999/miniz), and [Cinzel](https://github.com/NDISCOVER/Cinzel) / [Playfair Display](https://github.com/clauseggers/Playfair-Display). Full attributions and licenses are in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Copyright (C) 2026 kagaminehaku. Licensed under the **GNU General Public License v3.0 or later** ([LICENSE](LICENSE)); versions up to 0.6.0 remain under the MIT License.

*Disclaimer: OpenShiina is not affiliated with, endorsed, or sponsored by the developers of the ShiinaRio engine or any game publisher. All trademarks belong to their respective owners. Use it only with games you own.*
