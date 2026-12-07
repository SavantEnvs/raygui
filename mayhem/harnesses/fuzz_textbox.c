// Fuzz raygui's editable text controls (GuiTextBox in edit mode, GuiTextInputBox) with a stream of
// keyboard, typed-character and mouse events: cursor movement, UTF-8 insert/delete, selection, wrap.
#include <stdlib.h>
#include "fuzz_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    fuzz_init_window();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FuzzIn in = { data, size };
    int textSize = 2 + fin_u8(&in) % 255;          // buffer size the caller passes (2..256)
    uint8_t flags = fin_u8(&in);
    int initLen = fin_u8(&in) % textSize;          // initial NUL-terminated text fits in the buffer
    char *text = calloc(1, textSize);
    for (int i = 0; i < initLen && in.n; i++) { text[i] = (char)fin_u8(&in); if (!text[i]) break; }
    text[textSize - 1] = 0;

    Rectangle bounds = { 20, 20, (float)(20 + fin_u8(&in)*2), (float)(20 + fin_u8(&in)) };
    GuiSetStyle(DEFAULT, TEXT_WRAP_MODE, flags & 3);
    GuiSetStyle(TEXTBOX, TEXT_READONLY, (flags >> 2) & 1);
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, (flags >> 3) & 3);
    GuiSetStyle(TEXTBOX, TEXT_ALIGNMENT, (flags >> 5) & 3);
    bool inputBox = (flags >> 7) & 1;
    bool secret = false;
    int btn = -1;

    fuzz_reset_input();
    for (int frame = 0; frame < 32 && in.n; frame++)
    {
        fuzz_frame_events(&in, 8);
        BeginDrawing();
        if (inputBox)
            GuiTextInputBox((Rectangle){ 10, 10, 400, 200 }, "Title", "Message", text, textSize, "Ok;Cancel", &btn, &secret);
        else
            GuiTextBox(bounds, text, textSize, true);
        EndDrawing();
    }

    fuzz_reset_style();
    fuzz_reset_input();
    if (inputBox)
    {
        // GuiTextInputBox keeps its edit mode in a function-static (`static bool textEditMode`) that
        // fuzz_reset_input() cannot reach. End it the way a user would: a left click outside the
        // dialog. GuiTextBox ends edit mode on a click outside its bounds, but only with the default
        // style (not read-only, no wrap), hence after fuzz_reset_style(). With edit mode already
        // off, (0,0) misses the text box, the buttons and the close button, so the frame does nothing.
        PlayAutomationEvent((AutomationEvent){ .type = EV_MOUSE_POS, .params = { 0, 0 } });
        PlayAutomationEvent((AutomationEvent){ .type = EV_MOUSE_DOWN, .params = { MOUSE_BUTTON_LEFT } });
        BeginDrawing();
        GuiTextInputBox((Rectangle){ 10, 10, 400, 200 }, "Title", "Message", text, textSize, "Ok;Cancel", &btn, &secret);
        EndDrawing();
        fuzz_reset_input();
    }
    free(text);
    return 0;
}
