# OpenShiina native: the engine core in C++ under every player (README.md): the library
# openshiina_engine for the Avalonia players, the Nintendo Switch player (homebrew, libnx), the tools.
#
#   Linux, macOS:                         cmake -S native -B native/build-linux -G Ninja (build-macos)
#   Windows (the engine library):         MinGW UCRT64 (MSYS2), -B native/build-mingw -DCMAKE_SYSTEM_NAME=Windows
#   Windows (the tools, Visual Studio):   native/build-pc.cmd
#   Switch:                               native/build-switch.sh (devkitPro's Switch.cmake toolchain)
cmake_minimum_required(VERSION 3.20)
project(OpenShiinaNative C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
# MinGW's programs and library with its C++ runtime inside: run from anywhere, not only MSYS2's shell
if(MINGW)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        add_link_options(-static)
    else()
        add_link_options(-static -static-libgcc -static-libstdc++)
    endif()
endif()
# The version the Switch programs' NACP shows (the homebrew menu, the .nsp): -DOPENSHIINA_VERSION=,
# else the release's (release.yml's jobs set VERSION: "0.9.1", "0.0.0-dev.42"), else the C#
# projects' own "0.0.0-dev"; the NACP holds 15 characters of it
if(NOT OPENSHIINA_VERSION)
    if(NOT "$ENV{VERSION}" STREQUAL "")
        set(OPENSHIINA_VERSION "$ENV{VERSION}")
    else()
        set(OPENSHIINA_VERSION "0.0.0-dev")
    endif()
endif()
string(SUBSTRING "${OPENSHIINA_VERSION}" 0 15 OPENSHIINA_NACP_VERSION)
# The static libraries go into the shared openshiina_engine too
if(NOT NINTENDO_SWITCH)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

add_library(miniz STATIC third_party/miniz/miniz.c)
target_include_directories(miniz SYSTEM PUBLIC third_party/miniz)
# Only the mz_ names: the zlib ones would be inline functions each file leaves unused
target_compile_definitions(miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES)

add_library(openshiina_core STATIC
    src/archives/Decoder.cpp
    src/archives/EncryptionScheme.cpp
    src/archives/FormatManager.cpp
    src/archives/WarcOpener.cpp
    src/archives/WarcRangeDecoder.cpp
    src/formats/AsfAudio.cpp
    src/formats/AsfFile.cpp
    src/formats/ExeIcon.cpp
    src/formats/Mdct.cpp
    src/formats/Mi4.cpp
    src/formats/MovieAhead.cpp
    src/formats/MpegAudio.cpp
    src/formats/MpegVideo.cpp
    src/formats/Vc1Video.Blocks.cpp
    src/formats/Vc1Video.cpp
    src/formats/Vc1Video.Filters.cpp
    src/formats/Vc1Video.Motion.cpp
    src/formats/VlcTable.cpp
    src/formats/WmaAudio.cpp
    src/formats/WmaProAudio.cpp
    src/game/GameData.cpp
    src/game/GameSetup.cpp
    src/game/SchemeDetector.cpp
    src/game/TranslationTables.cpp
    src/io/ArcView.cpp
    src/io/Checksum.cpp
    src/platform/DibShapes.cpp
    src/platform/Files.cpp
    src/scripting/ParallelRows.cpp
    src/scripting/RoutineMemo.cpp
    src/scripting/ScnAddressSpace.cpp
    src/scripting/ScnOpcodes.cpp
    src/scripting/ScnFonts.cpp
    src/scripting/ScnGaiji.cpp
    src/scripting/ScnVm.cpp
    src/scripting/ScnVm.Accelerator.cpp
    src/scripting/ScnVm.Blur32.cpp
    src/scripting/ScnVm.Calc.cpp
    src/scripting/ScnVm.Core.cpp
    src/scripting/ScnVm.Draw.cpp
    src/scripting/ScnVm.Effects.cpp
    src/scripting/ScnVm.Enlarge16.cpp
    src/scripting/ScnVm.Enlarge32.cpp
    src/scripting/ScnVm.Engine233.cpp
    src/scripting/ScnVm.Engine234.cpp
    src/scripting/ScnVm.Engine250.cpp
    src/scripting/ScnVm.Events.cpp
    src/scripting/ScnVm.Files.cpp
    src/scripting/ScnVm.Gdi.cpp
    src/scripting/ScnVm.Input.cpp
    src/scripting/ScnVm.Layers.cpp
    src/scripting/ScnVm.Lines.cpp
    src/scripting/ScnVm.Menus.cpp
    src/scripting/ScnVm.Misc.cpp
    src/scripting/ScnVm.GraphMovie.cpp
    src/scripting/ScnVm.Movie.cpp
    src/scripting/ScnVm.Music.cpp
    src/scripting/ScnVm.Native.cpp
    src/scripting/ScnVm.NativeKernels.cpp
    src/scripting/ScnVm.NativeRoutines.cpp
    src/scripting/ScnVm.OldEngines.cpp
    src/scripting/ScnVm.Paint.cpp
    src/scripting/ScnVm.Pictures.cpp
    src/scripting/ScnVm.Printf.cpp
    src/scripting/ScnVm.ReadAhead.cpp
    src/scripting/ScnVm.RioSub.cpp
    src/scripting/ScnVm.Scale16.cpp
    src/scripting/ScnVm.Scale32.cpp
    src/scripting/ScnVm.Scale32Sse.cpp
    src/scripting/ScnVm.ScaleArea.cpp
    src/scripting/ScnVm.Sound.cpp
    src/scripting/ScnVm.Sprites.cpp
    src/scripting/ScnVm.Subpixel32.cpp
    src/scripting/ScnVm.Surfaces.cpp
    src/scripting/ScnVm.System.cpp
    src/scripting/ScnVm.Text.cpp
    src/scripting/ScnVm.Warp.cpp
    src/scripting/ScnVm.Window.cpp
    src/scripting/VectorRows.cpp
    src/scripting/X86Decoder.cpp
    src/scripting/X86Routine.cpp
    src/text/Text.cpp
    src/text/Unicode.cpp
    src/util/Encoding.cpp
)
# Text and shapes with GDI on Windows, as the C# player draws them there
if(WIN32)
    target_sources(openshiina_core PRIVATE src/platform/GdiFonts.cpp src/platform/GdiShapes.cpp)
    target_link_libraries(openshiina_core PUBLIC gdi32)
elseif(UNIX AND NOT NINTENDO_SWITCH AND NOT ANDROID)
    find_package(Threads REQUIRED)
    target_link_libraries(openshiina_core PUBLIC Threads::Threads)
endif()
target_include_directories(openshiina_core PUBLIC src)
target_include_directories(openshiina_core SYSTEM PUBLIC third_party/json)
target_link_libraries(openshiina_core PUBLIC miniz)

if(MSVC)
    # /fp:precise: no contractions of a * b + c, as in the C# player
    target_compile_options(openshiina_core PRIVATE /W4 /utf-8 /permissive- /fp:precise)
    target_compile_definitions(openshiina_core PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    # GCC fuses a * b + c by default on ARM: each operation must round as in the C# player. The
    # scripts' arithmetic wraps as C#'s int does (unchecked)
    target_compile_options(openshiina_core PRIVATE -Wall -Wextra -ffp-contract=off -fwrapv)
    # The pixel routines' loops vectorised (NEON on the Switch): devkitPro's Release is -O2
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        target_compile_options(openshiina_core PRIVATE -O3)
    endif()
endif()

# The sounds of the scripts (C# Audio, Formats/AudioDecoder): the mixer, the sound buffers and the
# music streams; Ogg Vorbis with stb_vorbis (public domain), MPEG audio with minimp3 (CC0), both
# built as they come
add_library(audio_codecs STATIC third_party/stb_vorbis/stb_vorbis.c src/audio/minimp3.c)
target_include_directories(audio_codecs SYSTEM PRIVATE third_party)
target_compile_definitions(audio_codecs PRIVATE STB_VORBIS_NO_STDIO)
if(MSVC)
    target_compile_options(audio_codecs PRIVATE /w)
else()
    target_compile_options(audio_codecs PRIVATE -w -O3)
endif()
add_library(openshiina_audio STATIC
    src/audio/AudioDecoder.cpp
    src/audio/ScnMixer.cpp
    src/audio/ScnMusic.cpp
    src/audio/ScnSound.cpp
    src/audio/WdlResampler.cpp
)
target_include_directories(openshiina_audio SYSTEM PRIVATE third_party)
target_link_libraries(openshiina_audio PUBLIC openshiina_core PRIVATE audio_codecs)
if(MSVC)
    target_compile_options(openshiina_audio PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(openshiina_audio PRIVATE -Wall -Wextra -O3)
endif()

if(NINTENDO_SWITCH)
    # devhost.nro: runs the .nro files nxlink sends, and the programs it runs come back to it
    add_executable(devhost tools/devhost/main.cpp tools/devhost/Mtp.cpp)
    target_link_libraries(devhost PRIVATE openshiina_core)
    target_compile_options(devhost PRIVATE -Wall -Wextra)
    nx_generate_nacp(devhost.nacp NAME "OpenShiina devhost" AUTHOR "kagaminehaku" VERSION "${OPENSHIINA_NACP_VERSION}")
    nx_create_nro(devhost NACP devhost.nacp)

    add_executable(arcdump tools/arcdump/ArcDump.cpp tools/arcdump/main_switch.cpp tools/devhost/DevHostReturn.cpp)
    target_include_directories(arcdump PRIVATE tools/devhost)
    target_link_libraries(arcdump PRIVATE openshiina_core)
    target_compile_options(arcdump PRIVATE -ffp-contract=off)
    # The romfs: Formats.Json from the C# player's data
    set(ARCDUMP_ROMFS "${CMAKE_CURRENT_BINARY_DIR}/arcdump-romfs")
    file(MAKE_DIRECTORY "${ARCDUMP_ROMFS}")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../src/OpenShiina.Core/Data/Formats.Json" "${ARCDUMP_ROMFS}/Formats.Json" COPYONLY)
    nx_generate_nacp(arcdump.nacp NAME "OpenShiina arcdump" AUTHOR "kagaminehaku" VERSION "${OPENSHIINA_NACP_VERSION}")
    nx_create_nro(arcdump NACP arcdump.nacp ROMFS "${ARCDUMP_ROMFS}")

    add_executable(spacetest tools/spacetest/SpaceTest.cpp tools/spacetest/main_switch.cpp tools/devhost/DevHostReturn.cpp)
    target_include_directories(spacetest PRIVATE tools/devhost)
    target_link_libraries(spacetest PRIVATE openshiina_core)
    target_compile_options(spacetest PRIVATE -Wall -Wextra)
    nx_generate_nacp(spacetest.nacp NAME "OpenShiina spacetest" AUTHOR "kagaminehaku" VERSION "${OPENSHIINA_NACP_VERSION}")
    nx_create_nro(spacetest NACP spacetest.nacp)

    # OpenShiina.nro: the player (SDL2 from devkitPro's portlibs); the romfs holds the C# player's
    # Data: Formats.Json and the opcode tables
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
    # The player draws with deko3d (player/ui); SDL is only its sound out
    add_executable(player player/main_switch.cpp player/FreeTypeFonts.cpp player/GameList.cpp player/GameMove.cpp player/Settings.cpp player/Strings.cpp player/TestRun.cpp player/ui/DekoAccelerator.cpp player/ui/Renderer.cpp player/ui/UiText.cpp
                          tools/devhost/DevHostReturn.cpp)
    target_include_directories(player PRIVATE player tools/devhost)
    target_link_libraries(player PRIVATE openshiina_core openshiina_audio deko3d PkgConfig::SDL2 PkgConfig::FREETYPE)
    target_compile_options(player PRIVATE -Wall -Wextra -O3)
    set(PLAYER_ROMFS "${CMAKE_CURRENT_BINARY_DIR}/player-romfs")
    file(MAKE_DIRECTORY "${PLAYER_ROMFS}/Data" "${PLAYER_ROMFS}/shaders")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../src/OpenShiina.Core/Data/Formats.Json" "${PLAYER_ROMFS}/Data/Formats.Json" COPYONLY)
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/../src/OpenShiina.Core/Data/ScnOps" DESTINATION "${PLAYER_ROMFS}/Data")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/player/romfs/ui" DESTINATION "${PLAYER_ROMFS}")
    # The shaders, compiled for the Tegra X1 when the player is built (uam), into the romfs; *_csh:
    # the GPU mode's kernels of the Switch's own
    set(PLAYER_SHADERS)
    foreach(shader ui_vsh:vert ui_fsh:frag picture_fsh:frag easu_fsh:frag rcas_fsh:frag scale32sse_csh:comp scale32fast_csh:comp enlarge32_csh:comp compose24_csh:comp)
        string(REPLACE ":" ";" parts "${shader}")
        list(GET parts 0 name)
        list(GET parts 1 stage)
        set(output "${PLAYER_ROMFS}/shaders/${name}.dksh")
        add_custom_command(OUTPUT "${output}"
            COMMAND "$ENV{DEVKITPRO}/tools/bin/uam" -s ${stage} -o "${output}" "${CMAKE_CURRENT_SOURCE_DIR}/player/shaders/${name}.glsl"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/player/shaders/${name}.glsl"
            COMMENT "uam ${name}.glsl")
        list(APPEND PLAYER_SHADERS "${output}")
    endforeach()
    # The GPU mode's compute shaders (player/compute, Vulkan GLSL, first written for the C# player's
    # Vulkan mode): their push constants become a uniform block (every parameter a 4-byte scalar, the same layout), and
    # "packed", a word mesa's GLSL keeps for itself, another name
    foreach(name subpixel32 rotatezoom scale enlarge16)
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/player/compute/${name}.comp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" text)
        string(REPLACE "layout(push_constant) uniform" "layout(std140, binding = 0) uniform" text "${text}")
        string(REGEX REPLACE "([^A-Za-z_])packed\\(" "\\1packedLanes(" text "${text}")
        set(glsl "${CMAKE_CURRENT_BINARY_DIR}/gpu/${name}.glsl")
        # subpixel32 and scale read and write the scripts' memory in place (DekoAccelerator): their
        # rows from a first word and a pitch, given after the C# player's parameters. scale also takes
        # Can Fes!'s first column with its last source pixel (ScnVm.Scale32.cpp, firstLast): that
        # pixel's lanes 0 and 2 and 1 and 3 with weights of their own, counted in the opaque test
        set(pairs)
        if(name STREQUAL "subpixel32")
            set(pairs "source[row * inPixels + at]=source[sourceWord + row * sourcePitch + at]"
                      "source[P * inPixels + s]=source[sourceWord + P * sourcePitch + s]"
                      "pixels[r * outPixels + o]=pixels[outputWord + r * outputPitch + o]"
                      "int copyAcross=int copyAcross@ int sourceWord@ int sourcePitch@ int outputWord@ int outputPitch")
        elseif(name STREQUAL "scale")
            set(pairs "y * width + x0=sourceWord + y * sourcePitch + x0"
                      "pixels[r * columnCount + c]=pixels[outputWord + r * outputPitch + c]"
                      "int mode=int mode@ int sourceWord@ int sourcePitch@ int outputWord@ int outputPitch@ int firstLastOn@ uint firstLastLo@ uint firstLastHi"
                      "addPixel(at, weight(last, wy), true)=addPixel(at, weight(last, wy), true)@
    if (c == 0 && firstLastOn != 0)
    {
        uint p = source[at]@
        uint lo = weight(firstLastLo, wy), hi = weight(firstLastHi, wy)@
        sums += uvec4((p & 0xFFu) * lo, ((p >> 8) & 0xFFu) * hi, ((p >> 16) & 0xFFu) * lo, (p >> 24) * hi)@
        if ((p >> 24) != 0xFFu)
            notOpaque++@
    }
   ")
        endif()
        if(pairs)
            foreach(pair ${pairs})
                string(FIND "${pair}" "=" at)
                string(SUBSTRING "${pair}" 0 ${at} from)
                math(EXPR at "${at} + 1")
                string(SUBSTRING "${pair}" ${at} -1 to)
                string(REPLACE "@" ";" to "${to}")
                string(FIND "${text}" "${from}" found)
                if(found EQUAL -1)
                    message(FATAL_ERROR "${name}.comp has no '${from}' any more")
                endif()
                string(REPLACE "${from}" "${to}" text "${text}")
            endforeach()
        endif()
        file(WRITE "${glsl}" "${text}")
        set(output "${PLAYER_ROMFS}/shaders/${name}.dksh")
        add_custom_command(OUTPUT "${output}"
            COMMAND "$ENV{DEVKITPRO}/tools/bin/uam" -s comp -o "${output}" "${glsl}"
            DEPENDS "${glsl}"
            COMMENT "uam ${name}.comp")
        list(APPEND PLAYER_SHADERS "${output}")
    endforeach()
    add_custom_target(player_shaders DEPENDS ${PLAYER_SHADERS})
    add_dependencies(player player_shaders)
    # (the .nro is made again when the .elf is, which its romfs's changes would not make: a
    # shader changed relinks the player)
    set_property(TARGET player APPEND PROPERTY LINK_DEPENDS ${PLAYER_SHADERS})
    nx_generate_nacp(player.nacp NAME "OpenShiina" AUTHOR "kagaminehaku" VERSION "${OPENSHIINA_NACP_VERSION}")
    nx_create_nro(player NACP player.nacp ICON "${CMAKE_CURRENT_SOURCE_DIR}/player/icon.jpg" ROMFS "${PLAYER_ROMFS}" OUTPUT OpenShiina.nro)
else()
    # The engine as a library for the players in other languages (include/openshiina.h, README.md):
    # one file with the C++ and C runtimes in it, only the os_ functions exported
    # The GPU mode on Vulkan (platform/VulkanAccelerator: vulkan-1 / libvulkan opened at run time, so
    # nothing to link) when the Vulkan headers are there: the compute shaders of player/vulkan, their
    # SPIR-V (player/vulkan/build.sh) put in the program as bytes. Without the headers, no GPU mode.
    # (asked of the compiler itself: a cross compiler must not take the host's headers)
    include(CheckIncludeFileCXX)
    check_include_file_cxx(vulkan/vulkan.h OPENSHIINA_VULKAN_HEADERS)
    if(OPENSHIINA_VULKAN_HEADERS AND NOT APPLE)
        set(vulkan_shaders scale enlarge16 rotatezoom subpixel32 scale32sse_csh enlarge32_csh)
        set(vulkan_source "${CMAKE_CURRENT_BINARY_DIR}/VulkanShaders.cpp")
        set(vulkan_text "// Made by CMakeLists.txt from player/vulkan/*.spv\n#include \"platform/VulkanAccelerator.h\"\n\n#include <cstring>\n\nnamespace openshiina::platform {\n\nnamespace {\n\n")
        set(vulkan_table "")
        foreach(shader ${vulkan_shaders})
            set(spv "${CMAKE_CURRENT_SOURCE_DIR}/player/vulkan/${shader}.spv")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${spv}")
            file(READ "${spv}" bytes HEX)
            string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
            string(APPEND vulkan_text "alignas(4) const unsigned char k_${shader}[] = {${bytes}};\n")
            string(APPEND vulkan_table "    {\"${shader}\", k_${shader}, sizeof k_${shader}},\n")
        endforeach()
        string(APPEND vulkan_text "\nstruct Shader\n{\n    const char* Name;\n    const unsigned char* Code;\n    size_t Bytes;\n};\n\nconst Shader k_shaders[] = {\n${vulkan_table}};\n\n} // namespace\n\n")
        string(APPEND vulkan_text "bool VulkanAccelerator::Shader(const std::string& name, const uint32_t*& code, size_t& bytes)\n{\n    for (const auto& s : k_shaders)\n        if (name == s.Name)\n        {\n            code = reinterpret_cast<const uint32_t*>(s.Code);\n            bytes = s.Bytes;\n            return true;\n        }\n    return false;\n}\n\n} // namespace openshiina::platform\n")
        # (written only when it changes: no rebuild at every configure)
        set(vulkan_old "")
        if(EXISTS "${vulkan_source}")
            file(READ "${vulkan_source}" vulkan_old)
        endif()
        if(NOT vulkan_old STREQUAL vulkan_text)
            file(WRITE "${vulkan_source}" "${vulkan_text}")
        endif()
        add_library(openshiina_vulkan STATIC src/platform/VulkanAccelerator.cpp "${vulkan_source}")
        target_link_libraries(openshiina_vulkan PUBLIC openshiina_core)
        target_include_directories(openshiina_vulkan PRIVATE src)
        target_compile_definitions(openshiina_vulkan PUBLIC OPENSHIINA_VULKAN)
        if(NOT MSVC)
            target_compile_options(openshiina_vulkan PRIVATE -Wall -Wextra -O2)
        endif()
        if(NOT WIN32)
            target_link_libraries(openshiina_vulkan PRIVATE ${CMAKE_DL_LIBS})
        endif()
        message(STATUS "Vulkan GPU mode: yes")
    else()
        message(STATUS "Vulkan GPU mode: none (no vulkan/vulkan.h, or macOS)")
    endif()

    add_library(openshiina_engine SHARED src/api/Engine.cpp)
    target_include_directories(openshiina_engine PUBLIC include)
    target_link_libraries(openshiina_engine PRIVATE openshiina_core openshiina_audio)
    if(TARGET openshiina_vulkan)
        target_link_libraries(openshiina_engine PRIVATE openshiina_vulkan)
    endif()
    set_target_properties(openshiina_engine PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    # Linux, Android and macOS: libopenshiina_engine.so / .dylib, as .NET looks for it; on Linux its
    # C++ runtime inside (the players run on distributions older than the build's), on Android 16 KB
    # pages, on macOS the system libc++
    if(UNIX)
        set_target_properties(openshiina_engine PROPERTIES PREFIX "lib")
    endif()
    if(ANDROID)
        target_link_options(openshiina_engine PRIVATE -Wl,-z,max-page-size=16384)
    elseif(UNIX AND NOT APPLE)
        target_link_options(openshiina_engine PRIVATE -static-libstdc++ -static-libgcc)
    endif()
    if(MSVC)
        target_compile_options(openshiina_engine PRIVATE /W4 /utf-8 /permissive-)
    else()
        target_compile_options(openshiina_engine PRIVATE -Wall -Wextra -O3)
    endif()

    add_executable(arcdump tools/arcdump/ArcDump.cpp tools/arcdump/main.cpp)
    target_link_libraries(arcdump PRIVATE openshiina_core)

    add_executable(readbench tools/readbench/main.cpp)
    target_link_libraries(readbench PRIVATE openshiina_core)
    if(NOT MSVC)
        target_compile_options(readbench PRIVATE -Wall -Wextra)
    endif()

    add_executable(spacetest tools/spacetest/SpaceTest.cpp tools/spacetest/main.cpp)
    target_link_libraries(spacetest PRIVATE openshiina_core)

    if(WIN32)
        # scnrun: a game's scripts on the C++ interpreter, to compare with the C# player's ScnBoot
        add_executable(scnrun tools/scnrun/main.cpp)
        target_link_libraries(scnrun PRIVATE openshiina_core)
        # ellipsecheck: DibShapes (the Switch's ellipses) against GDI, the C# GdiEllipseCheck's fixed cases
        add_executable(ellipsecheck tools/ellipsecheck/main.cpp)
        target_link_libraries(ellipsecheck PRIVATE openshiina_core)
        if(MSVC)
            target_compile_options(scnrun PRIVATE /W4 /utf-8 /permissive-)
            target_compile_definitions(scnrun PRIVATE _CRT_SECURE_NO_WARNINGS)
            target_compile_options(ellipsecheck PRIVATE /W4 /utf-8 /permissive-)
        else()
            # (dbghelp for SCNRUN_BIG's stacks: MSVC's #pragma lib)
            target_link_libraries(scnrun PRIVATE dbghelp)
        endif()
    endif()
    # moviecheck: each frame of an MPEG-1 or Windows Media movie as the C# player's decoders make it (SHA-256s)
    add_executable(moviecheck tools/moviecheck/main.cpp)
    target_link_libraries(moviecheck PRIVATE openshiina_core)
    # gaijicheck: the translation code on test data, as the C# player's makes it
    add_executable(gaijicheck tools/gaijicheck/main.cpp)
    target_link_libraries(gaijicheck PRIVATE openshiina_core)
    # scnboot: the C# test runner ScnBoot on the C++ core, its switches and output (tests/sweep.ps1)
    add_executable(scnboot tools/scnboot/main.cpp)
    target_include_directories(scnboot SYSTEM PRIVATE third_party)
    target_link_libraries(scnboot PRIVATE openshiina_core openshiina_audio audio_codecs)
    if(NOT MSVC)
        target_compile_options(scnboot PRIVATE -Wall -Wextra)
    endif()
    # SCNBOOT_GPU: the GPU mode on Vulkan
    if(TARGET openshiina_vulkan)
        target_link_libraries(scnboot PRIVATE openshiina_vulkan)
    endif()
    # kernelcheck: the vector rows (VectorRows.h, SSE2 / NEON / AVX2) against their plain loops
    add_executable(kernelcheck tools/kernelcheck/main.cpp)
    target_link_libraries(kernelcheck PRIVATE openshiina_core)
    # routinecheck: the x86 routines' signatures against the C# player's (ScnTools routines)
    add_executable(routinecheck tools/routinecheck/main.cpp)
    target_link_libraries(routinecheck PRIVATE openshiina_core)
    if(MSVC)
        target_compile_options(routinecheck PRIVATE /W4 /utf-8 /permissive-)
        target_compile_options(spacetest PRIVATE /W4 /utf-8 /permissive-)
    endif()
    # The tools' wmain (their arguments in UTF-16) is MinGW's -municode
    if(MINGW)
        foreach(tool arcdump readbench moviecheck gaijicheck routinecheck scnrun scnboot)
            if(TARGET ${tool})
                target_link_options(${tool} PRIVATE -municode)
            endif()
        endforeach()
    endif()
endif()
