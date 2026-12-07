// Known-answer tests for raygui's untrusted-input paths, against the files upstream ships:
//  - GuiLoadStyle() on styles/cyber/style_cyber.rgs (binary) and .rgs.txt (text) must yield exactly the
//    properties upstream exported in styles/cyber/style_cyber.h, and the binary style's 188-glyph font;
//  - GuiLoadIconsFromMemory() on icons/raygui_icons.rgi must yield icons/raygui_icons.h's bitmaps + names;
//  - GuiTextBox()/GuiValueBox() in edit mode must apply typed characters, cursor keys and backspace.
// Prints one "PASS <name>"/"FAIL <name>" line per check; mayhem/test.sh counts them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"

static int test_chars[64], test_char_count, test_char_pos;
static int TestGetCharPressed(void) { return test_char_pos < test_char_count ? test_chars[test_char_pos++] : 0; }
#define GUI_INPUT_KEY TestGetCharPressed()   // raygui's codepoint-input hook

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
#include "style_cyber.h"

extern const unsigned int *ref_icons;
extern const int ref_icons_count;

static int failures = 0;
static void check(const char *name, int ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", name); if (!ok) failures++; }

static int style_matches_cyber(void)
{
    for (int i = 0; i < CYBER_STYLE_PROPS_COUNT; i++)
        if (GuiGetStyle(cyberStyleProps[i].controlId, cyberStyleProps[i].propertyId) != cyberStyleProps[i].propertyValue)
        { fprintf(stderr, "prop %d/%d: got 0x%08x want 0x%08x\n", cyberStyleProps[i].controlId, cyberStyleProps[i].propertyId,
            GuiGetStyle(cyberStyleProps[i].controlId, cyberStyleProps[i].propertyId), cyberStyleProps[i].propertyValue); return 0; }
    return 1;
}

// Run text-box frames until every queued codepoint is consumed (raygui takes one per frame).
static void type_textbox(Rectangle box, char *text, int size, const int *cps, int n)
{
    memcpy(test_chars, cps, n*sizeof(int)); test_char_count = n; test_char_pos = 0;
    for (int i = 0; i < n + 1; i++) { BeginDrawing(); GuiTextBox(box, text, size, true); EndDrawing(); }
}
static void type_valuebox(Rectangle box, int *value, int lo, int hi, const int *cps, int n)
{
    memcpy(test_chars, cps, n*sizeof(int)); test_char_count = n; test_char_pos = 0;
    for (int i = 0; i < n + 1; i++) { BeginDrawing(); GuiValueBox(box, NULL, value, lo, hi, true); EndDrawing(); }
}

static void key(int type, int k) { PlayAutomationEvent((AutomationEvent){ .type = type, .params = { k } }); }

int main(int argc, char **argv)
{
    const char *root = argc > 1 ? argv[1] : ".";
    char path[1024];
    SetTraceLogLevel(LOG_NONE);
    InitWindow(640, 480, "raygui-selftest");

    // --- styles ---
    int defaultText = GuiGetStyle(DEFAULT, TEXT_COLOR_NORMAL);
    snprintf(path, sizeof(path), "%s/styles/cyber/style_cyber.rgs", root);
    GuiLoadStyle(path);
    check("style_binary_props", style_matches_cyber());
    Font f = GuiGetFont();
    check("style_binary_font", f.glyphCount == 188 && f.baseSize == 14 && f.texture.id != GetFontDefault().texture.id);
    GuiLoadStyleDefault();
    check("style_default_restored", GuiGetStyle(DEFAULT, TEXT_COLOR_NORMAL) == defaultText && GuiGetStyle(DEFAULT, TEXT_COLOR_NORMAL) != (int)0x51bfd3ff);
    snprintf(path, sizeof(path), "%s/styles/cyber/style_cyber.rgs.txt", root);
    GuiLoadStyle(path);
    check("style_text_props", style_matches_cyber());
    GuiLoadStyleDefault();

    // --- icons ---
    snprintf(path, sizeof(path), "%s/icons/raygui_icons.rgi", root);
    int size = 0;
    unsigned char *rgi = LoadFileData(path, &size);
    check("icons_file_read", rgi != NULL && size > 12);
    char **names = rgi ? GuiLoadIconsFromMemory(rgi, size, true) : NULL;
    check("icons_bitmaps", names && memcmp(GuiGetIcons(), ref_icons, ref_icons_count*sizeof(unsigned int)) == 0);
    check("icons_names", names && strcmp(names[0], "NONE") == 0 && strcmp(names[1], "FOLDER_FILE_OPEN") == 0);
    if (names) { for (int i = 0; i < RAYGUI_ICON_MAX_ICONS; i++) free(names[i]); free(names); }
    UnloadFileData(rgi);
    check("icon_text", strcmp(GuiIconText(12, "Hi"), "#012#Hi") == 0);

    // --- text box editing ---
    char text[16] = "ab";
    Rectangle box = { 10, 10, 200, 30 };
    const int typed[] = { 'c', 'd', 0x00e9 /* é: 2 UTF-8 bytes */ };
    textBoxCursorIndex = 2;   // caret at the end of "ab", as after clicking into the box
    type_textbox(box, text, sizeof(text), typed, 3);
    check("textbox_type_utf8", strcmp(text, "abcd\xc3\xa9") == 0);
    key(2, KEY_BACKSPACE);
    BeginDrawing(); GuiTextBox(box, text, sizeof(text), true); EndDrawing();
    key(1, KEY_BACKSPACE);
    BeginDrawing(); GuiTextBox(box, text, sizeof(text), true); EndDrawing();
    check("textbox_backspace_utf8", strcmp(text, "abcd") == 0);
    key(2, KEY_HOME);
    BeginDrawing(); GuiTextBox(box, text, sizeof(text), true); EndDrawing();
    key(1, KEY_HOME);
    const int x[] = { 'X' };
    type_textbox(box, text, sizeof(text), x, 1);
    check("textbox_home_insert", strcmp(text, "Xabcd") == 0);
    char small[4] = "";
    textBoxCursorIndex = 0;
    const int many[] = { 'q', 'r', 's', 't', 'u' };
    type_textbox(box, small, sizeof(small), many, 5);
    check("textbox_respects_size", strcmp(small, "qrs") == 0);

    // --- value box ---
    int value = 0;
    textBoxCursorIndex = 0;
    const int digits[] = { '4', '2' };
    type_valuebox(box, &value, 0, 100, digits, 2);
    check("valuebox_digits", value == 42);
    type_valuebox(box, &value, 0, 100, digits, 2);
    check("valuebox_append", value == 4242);   // not clamped while editing
    key(2, KEY_ENTER);
    BeginDrawing(); GuiValueBox(box, NULL, &value, 0, 100, true); EndDrawing();
    key(1, KEY_ENTER);
    check("valuebox_clamped_on_enter", value == 100);

    CloseWindow();
    printf("SELFTEST %s\n", failures ? "FAILED" : "OK");
    return failures ? 1 : 0;
}
