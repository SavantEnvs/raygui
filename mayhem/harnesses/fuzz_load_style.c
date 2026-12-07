// Fuzz raygui's style loader: GuiLoadStyle() on a .rgs file (text format, or binary format with its
// DEFLATE-compressed font atlas, glyph rectangles and glyph info), then draw a frame with the result.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "fuzz_common.h"

static char style_dir[256];
static char style_path[300];

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    fuzz_init_window();
    // A private, empty directory: text styles name font/charset files relative to the style file.
    const char *tmp = getenv("TMPDIR");
    snprintf(style_dir, sizeof(style_dir), "%s/raygui-style-XXXXXX", (tmp && *tmp) ? tmp : "/tmp");
    if (!mkdtemp(style_dir)) abort();
    snprintf(style_path, sizeof(style_path), "%s/style.rgs", style_dir);
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // GuiLoadStyle() treats a file not starting with '#' as binary .rgs, whose layout (see the table in
    // GuiLoadStyleFromMemory) begins with a fixed 12-byte header: signature, version, reserved,
    // property count. Shorter binary data is not an .rgs file.
    if (size < 12 && (size == 0 || data[0] != '#')) return -1;

    FILE *f = fopen(style_path, "wb");
    if (!f) abort();
    if (size && fwrite(data, 1, size, f) != size) abort();
    fclose(f);

    GuiLoadStyle(style_path);

    char text[32] = "fuzz #12#text";
    int active = 0;
    BeginDrawing();
    GuiLabel((Rectangle){ 10, 10, 200, 20 }, "Label #5#with icon");
    GuiButton((Rectangle){ 10, 40, 120, 30 }, "Button");
    GuiTextBox((Rectangle){ 10, 80, 200, 30 }, text, sizeof(text), false);
    GuiComboBox((Rectangle){ 10, 120, 200, 30 }, "One;Two;Three", &active);
    EndDrawing();

    fuzz_reset_style();   // also unloads a font the style loaded
    unlink(style_path);
    return 0;
}
