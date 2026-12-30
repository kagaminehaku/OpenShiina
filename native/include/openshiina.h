/* OpenShiina's engine as a library (openshiina_engine): the C++ core the Switch player runs on, for
 * the players and tools in other languages (the Avalonia players call it from C#). C linkage, one
 * version number: a player built against another version is refused by os_create.
 *
 * Threads: every call on one engine from one thread at a time (the player's game thread), except
 * os_mix, made from the player's sound thread. Several engines may live side by side.
 * Text: UTF-8 everywhere. Nothing thrown crosses the boundary: errors are return values and
 * os_report(engine, "error"). docs/hybrid.md has the plan this is step 1 of. */
#ifndef OPENSHIINA_H
#define OPENSHIINA_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(OPENSHIINA_BUILDING)
#define OS_API __declspec(dllexport)
#else
#define OS_API __declspec(dllimport)
#endif
#elif defined(__GNUC__)
#define OS_API __attribute__((visibility("default")))
#else
#define OS_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define OS_VERSION 1

typedef struct os_engine os_engine;

/* CreateFontA's arguments; the face's name in UTF-8. */
typedef struct os_font_request
{
    int32_t height, width, escapement, orientation, weight;
    int32_t italic, underline, strike_out, char_set, quality, pitch_and_family;
    const char* face;
} os_font_request;

/* GetGlyphOutline's GLYPHMETRICS, and the bits' row pitch. */
typedef struct os_glyph
{
    int32_t black_box_x, black_box_y, origin_x, origin_y, cell_inc_x, cell_inc_y, pitch;
} os_glyph;

/* What the engine asks of the player. Any of them may be null (then: nothing happens, the message
 * box answers yes / OK). `size` is sizeof(os_callbacks) as the player was built: fields added in a
 * later version are read only when the player's struct has them. */
typedef struct os_callbacks
{
    int32_t size;
    void* user;
    /* A line for the player's log (a script error passed over, a message box's text...). */
    void (*log)(void* user, const char* line);
    /* SetWindowText. */
    void (*set_title)(void* user, const char* title);
    void (*set_full_screen)(void* user, int32_t full_screen);
    /* MessageBoxA: the button as Windows numbers it (1 OK, 2 cancel, 6 yes, 7 no). Called on the
     * engine's thread, inside os_frame: the player waits for the answer. */
    int32_t (*message_box)(void* user, const char* text, const char* caption, int32_t type);
    /* SetCursorPos: the scripts move the mouse to a point of the game's picture. */
    void (*set_mouse)(void* user, int32_t x, int32_t y);
    /* SetCursor: the mouse pointer shown over the game, or hidden. */
    void (*show_pointer)(void* user, int32_t shown);

    /* The game's text, drawn by the player's fonts (GDI's calls, as the scripts make them): all of
     * font_create to font_glyph, or none (then GDI on Windows, no text elsewhere). Text is
     * Shift-JIS bytes as the scripts have it; a font is a handle the player makes, never 0. */
    /* CreateFontA: 0 when it cannot be made. */
    int32_t (*font_create)(void* user, const os_font_request* request);
    void (*font_delete)(void* user, int32_t font);
    /* GetTextExtentPoint32 (font 0: the font a new device context has). */
    void (*font_extent)(void* user, int32_t font, const uint8_t* text, int32_t length, int32_t* width, int32_t* height);
    /* tmAscent of GetTextMetrics. */
    int32_t (*font_ascent)(void* user, int32_t font);
    /* GetGlyphOutline (GGO_GRAY8 levels 0-64) of a character code: a byte, or lead byte * 256 +
     * trail byte. The metrics into glyph, the bits (pitch * black_box_y bytes) into bits when
     * bits_size holds them; returns the bits' size (called again with room when it was more). */
    int32_t (*font_glyph)(void* user, int32_t font, int32_t code, os_glyph* glyph, uint8_t* bits, int32_t bits_size);
    /* AddFontMemResourceEx: the fonts of a TrueType / OpenType file for these fonts alone; how many
     * were added. May be null. */
    int32_t (*font_add_memory)(void* user, const uint8_t* data, int32_t size);
    /* The characters the gaiji codes of a translation stand for (UTF-8), all of them each time
     * they change, before the text that has them. May be null. */
    void (*font_gaiji)(void* user, int32_t count, const int32_t* codes, const char* const* texts);
    /* Fixed-pitch Japanese faces for op_006F (EnumFontFamiliesExA, SHIFTJIS_CHARSET): up to
     * max_count 32-byte null-terminated Shift-JIS face names written into buffer; returns the
     * total number of faces (called again with room when it was more). May be null. */
    int32_t (*font_faces)(void* user, uint8_t* buffer, int32_t max_count);
} os_callbacks;

/* A rectangle of the game's picture, left and top included, right and bottom not (empty when
 * right <= left or bottom <= top). */
typedef struct os_area
{
    int32_t left, top, right, bottom;
} os_area;

/* os_frame's results. */
#define OS_RUNNING 1
#define OS_ENDED 0
#define OS_ERROR (-1)

/* The library's own version (OS_VERSION as it was built). */
OS_API int32_t os_version(void);

/* A game started: data_folder holds Formats.Json and ScnOps (the players' Data folder), the game's
 * save data goes to saves_root/<the game's name>. Null when the game cannot start, with the reason
 * in error (error_size bytes at most, ended by a zero). The callbacks are copied; `user` must stay
 * valid until os_destroy. The first script is loaded; nothing runs before the first os_frame. */
OS_API os_engine* os_create(int32_t version, const os_callbacks* callbacks, const char* data_folder, const char* game_folder,
                            const char* saves_root, char* error, int32_t error_size);

/* The engine and its threads stopped; when it was the last engine, the routines' thread pool too,
 * so the library can be unloaded. Null is passed over. */
OS_API void os_destroy(os_engine* engine);

/* One frame: the scripts run until they show a picture. `milliseconds` is the clock the scripts
 * read (timeGetTime) during it, from any fixed point: the player's own, or 1000 / 60 a frame for
 * runs that must give the same frames each time. OS_RUNNING, OS_ENDED when the scripts quit, or
 * OS_ERROR (os_report(engine, "error") tells what; the engine runs no more). */
OS_API int32_t os_frame(os_engine* engine, uint32_t milliseconds);

/* A window message as Windows numbers it: keys (WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN), the mouse
 * (WM_MOUSEMOVE, the buttons, WM_MOUSEWHEEL; points in pixels of the game's picture, as lParam
 * holds them), WM_ACTIVATEAPP (wParam 1 in front, 0 behind) and WM_CLOSE; WM_SYSKEYDOWN of Enter
 * with Alt (lParam bit 29) is the scripts' full screen switch (Alt+Enter). The engine keeps the
 * keys and buttons held and the mouse's place from them (WM_MOUSEMOVE only moves it, as the C#
 * players never pass it to the scripts). Returns 1, or for WM_CLOSE 1 when the
 * game may close and 0 when its scripts keep it open (they ask first). */
OS_API int32_t os_message(os_engine* engine, uint32_t message, intptr_t wparam, intptr_t lparam);

/* The game's picture: 24-bit BGR rows, top first, `stride` bytes apart; valid until the next
 * os_frame or os_message. `changed` (may be null) gets the part that changed since the last call. */
OS_API const uint8_t* os_picture(os_engine* engine, int32_t* width, int32_t* height, int32_t* stride, os_area* changed);

/* The mix of the game's sounds: `frames` stereo frames of 32-bit floats at 44,100 Hz, interleaved
 * (left, right). From the player's sound thread; silence once the engine is in test mode. */
OS_API void os_mix(os_engine* engine, float* samples, int32_t frames);

/* A setting, before the first frame unless said otherwise; 1 when it was known and taken.
 *   "test" "1": as the test runners (ScnBoot, scnrun) run a game: no sound buffers, music never
 *     decoded and always playing, the files read on the scripts' thread, so the same input gives
 *     the same frames on every run.
 *   "background_load" "0" / "1": the background loader on its own thread (default 1, the players').
 *   "read_ahead" "0" / "1": the files a scenario names read ahead (default 1).
 *   "translation": "" the game folder's own translation folder (default), "none" the game as it
 *     shipped, or a folder to read the translation's files from (a shared one the player downloaded).
 *   "play_from": "FILE.TXT:line" (line from 1), then the game's scenarios, a line each: the game
 *     plays from that line once the scripts read the first of them (a new game); its saves stay in
 *     memory from then on (OpenShiina Tools' Play from here).
 *   "lines" "1" / "0", at any time: the message lines shown are looked for, os_report "line" has
 *     the last one ("MAK00.TXT:28").
 *   "reload_translation", at any time: the translation's files changed (OpenShiina Tools saved
 *     them); the scenarios read from now on have the new text.
 *   "fonts_changed", at any time: the player's fonts draw differently now (the size of a
 *     translation's letters); the glyphs are asked of them again from the next character on.
 *   "code_page": "932", "950" or "936": the code page of the game's text, in place of the one its
 *     scenarios or SCN modules tell (os_report "code_page").
 *   "file_cache": the bytes of the archives' decoded files kept in memory (default 64 MB).
 *   "pause_in_background" "0" / "1", at any time: the game stands still while its window is
 *     behind (WM_ACTIVATEAPP 0) even when its RIO.INI lets it go on.
 *   "joypad": "1" the scripts read joystick 0 whatever RIO.INI says, "0" never, "ini" as it says.
 *   "joystick", at any time: "x,y,buttons" (X and Y from 0 to 65535, 32767 in the middle; bit 0
 *     button 1) as the player reads its game controller, anything else none.
 *   "perf" "0" / "1", at any time: the routines and opcodes are timed (os_report "perf").
 *   "gpu" "1" / "0": the GPU mode on Vulkan (default 0): the routines a PC's GPU does faster than
 *     its CPU on the GPU, an integrated one first (it reads the scripts' memory where it is). 0 when
 *     there is none (no Vulkan driver, or a library built without it): os_report "gpu" says why. */
OS_API int32_t os_set(os_engine* engine, const char* setting, const char* value);

/* A text the engine has: "error" (the last error, with where in the scripts), "game" (the game's
 * name), "engine" (its engine version, "2.47"), "code_page" (the code page of the game's text and
 * of the bytes given to the font callbacks: "932" Shift-JIS, "950" Big5 or "936" GBK for a Chinese
 * release whose scenarios or SCN modules are in it), "line" (the message line shown last: os_set
 * "lines"), "gpu" (the GPU of os_set "gpu", or "none: " and why), "perf" (the routines and opcodes that took the most time since the last "perf", a
 * line each: os_set "perf"). Copied to buffer (size bytes at most, ended by a zero); returns the text's length in
 * bytes, so a call with size 0 asks how much room it needs; -1 for a name it does not know. */
OS_API int32_t os_report(os_engine* engine, const char* what, char* buffer, int32_t size);

#ifdef __cplusplus
}
#endif

#endif
