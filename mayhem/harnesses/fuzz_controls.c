// Fuzz raygui's control text and geometry handling: the input supplies the control text (';'/'\n'
// item splitting, '#NNN#' icon prefixes, wrapping), bounds, content rectangles, scroll and selection
// state, a few text style properties, and mouse/keyboard events, for the list/tab/dropdown/combo/
// toggle/message/scroll-panel/slider/grid/color controls.
#include <stdlib.h>
#include "fuzz_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    fuzz_init_window();
    return 0;
}

static float fin_coord(FuzzIn *in) { return (float)(fin_u16(in) % 1024) - 64.0f; }
static float fin_len(FuzzIn *in) { return (float)(fin_u16(in) % 1024); }

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FuzzIn in = { data, size };
    uint8_t which = fin_u8(&in);
    uint8_t style = fin_u8(&in);
    Rectangle bounds = { fin_coord(&in), fin_coord(&in), fin_len(&in), fin_len(&in) };
    Rectangle content = { 0, 0, fin_len(&in) * 4, fin_len(&in) * 4 };
    Vector2 scroll = { -fin_len(&in), -fin_len(&in) };
    // Selection state starts valid (index 0, as a caller's state does); mouse/keyboard events move it.
    int scrollIndex = 0, active = 0;
    // GuiGrid divides by spacing/subdivs to size its cells; a grid needs both positive.
    float gridSpacing = (float)(1 + (fin_u8(&in) & 63));
    int gridSubdivs = 1 + (fin_u8(&in) & 15);
    float fvalue = (float)(int16_t)fin_u16(&in);
    int nframes = 1 + fin_u8(&in) % 4;

    // Control text: the next length-prefixed chunk, NUL-terminated.
    size_t tlen = fin_u16(&in) % 1024;
    if (tlen > in.n) tlen = in.n;
    char *text = malloc(tlen + 1);
    memcpy(text, in.p, tlen);
    text[tlen] = 0;
    in.p += tlen; in.n -= tlen;

    GuiSetStyle(DEFAULT, TEXT_WRAP_MODE, style & 3);
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, (style >> 2) & 3);
    GuiSetStyle(DEFAULT, TEXT_LINE_SPACING, 8 + ((style >> 4) & 7) * 4);
    if (style & 0x80) GuiEnableTooltip(); else GuiDisableTooltip();
    GuiSetTooltip(text);

    fuzz_reset_input();
    for (int frame = 0; frame < nframes; frame++)
    {
        fuzz_frame_events(&in, 6);
        BeginDrawing();
        Rectangle view = { 0 };
        Vector2 cell = { 0 };
        Color color = { 10, 20, 30, 255 };
        bool toggle = false;
        int focus = 0;
        switch (which % 14)
        {
            case 0: GuiListView(bounds, text, &scrollIndex, &active); break;
            case 1: GuiTabBar(bounds, text, &scrollIndex, &active); break;
            case 2: GuiDropdownBox(bounds, text, &active, (which >> 4) & 1); break;
            case 3: GuiComboBox(bounds, text, &active); break;
            case 4: GuiToggleGroup(bounds, text, &active); break;
            case 5: GuiMessageBox(bounds, "Title", text, "Ok;Cancel;#12#Retry", &active); break;
            case 6: GuiLabel(bounds, text); GuiButton(bounds, text); break;
            case 7: GuiScrollPanel(bounds, text, content, &scroll, &view); break;
            case 8: GuiSlider(bounds, text, text, &fvalue, -100.0f, gridSpacing * 10.0f); break;
            case 9: GuiGrid(bounds, text, gridSpacing, gridSubdivs, &cell); break;
            case 10: GuiColorPicker(bounds, text, &color); break;
            case 11: GuiToggleSlider(bounds, text, &active); break;
            case 12: GuiWindowBox(bounds, text); GuiGroupBox(bounds, text); GuiStatusBar(bounds, text); break;
            case 13: GuiCheckBox(bounds, text, &toggle); GuiToggle(bounds, text, &toggle);
                     GuiLabelButton(bounds, text); (void)focus; break;
        }
        EndDrawing();
    }

    free(text);
    GuiSetTooltip(NULL);
    GuiDisableTooltip();
    fuzz_reset_style();
    fuzz_reset_input();
    return 0;
}
