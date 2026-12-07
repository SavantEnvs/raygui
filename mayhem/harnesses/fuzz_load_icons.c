// Fuzz raygui's icon-pack loader GuiLoadIconsFromMemory() (.rgi), then draw the loaded icons.
#include <stdlib.h>
#include "fuzz_common.h"

static unsigned int *default_icons;           // raygui's built-in icon set (static array)
static unsigned char *default_rgi;            // the built-in set re-encoded as .rgi, to reset state
static int default_rgi_size;

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    fuzz_init_window();
    default_icons = GuiGetIcons();
    int dataSize = RAYGUI_ICON_MAX_ICONS*RAYGUI_ICON_DATA_ELEMENTS*(int)sizeof(unsigned int);
    default_rgi_size = 12 + RAYGUI_ICON_MAX_ICONS*RAYGUI_ICON_MAX_NAME_LENGTH + dataSize;
    default_rgi = calloc(1, default_rgi_size);
    short hdr[4] = { 100, 0, RAYGUI_ICON_MAX_ICONS, RAYGUI_ICON_SIZE };
    memcpy(default_rgi, "rGI ", 4);
    memcpy(default_rgi + 4, hdr, sizeof(hdr));
    memcpy(default_rgi + 12 + RAYGUI_ICON_MAX_ICONS*RAYGUI_ICON_MAX_NAME_LENGTH, default_icons, dataSize);
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // The .rgi format starts with a fixed 12-byte header (signature, version, reserved, icon count,
    // icon size: see the layout table in GuiLoadIconsFromMemory); shorter data is not an .rgi file.
    if (size < 12) return -1;

    char **names = GuiLoadIconsFromMemory(data, (int)size, true);
    if (names)
    {
        for (int i = 0; i < RAYGUI_ICON_MAX_ICONS; i++) free(names[i]);
        free(names);
    }

    // Draw only icons the file declared, in the size raygui was compiled for.
    short iconCount, iconSize;
    memcpy(&iconCount, data + 8, 2);
    memcpy(&iconSize, data + 10, 2);
    if (memcmp(data, "rGI ", 4) == 0 && iconSize == RAYGUI_ICON_SIZE && iconCount > 0)
    {
        BeginDrawing();
        int n = iconCount < RAYGUI_ICON_MAX_ICONS ? iconCount : RAYGUI_ICON_MAX_ICONS;
        for (int i = 0; i < n; i++) GuiDrawIcon(i, (i % 32)*18, (i / 32)*18, 1, BLACK);
        GuiButton((Rectangle){ 10, 300, 120, 30 }, GuiIconText(n - 1, "icon"));
        EndDrawing();
    }

    // Restore the built-in icon set, then free the buffer the fuzz input made raygui allocate.
    unsigned int *loaded = GuiGetIcons();
    GuiLoadIconsFromMemory(default_rgi, default_rgi_size, false);
    if (loaded != default_icons) free(loaded);
    return 0;
}
