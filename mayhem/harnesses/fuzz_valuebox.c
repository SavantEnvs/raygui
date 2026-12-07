// Fuzz raygui's numeric edit controls (GuiValueBox, GuiSpinner, GuiValueBoxFloat in edit mode) with a
// stream of keyboard, typed-character and mouse events.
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
    int minValue = (int)(fin_u16(&in) | ((uint32_t)fin_u16(&in) << 16));
    int maxValue = (int)(fin_u16(&in) | ((uint32_t)fin_u16(&in) << 16));
    int value = (int)(fin_u16(&in) | ((uint32_t)fin_u16(&in) << 16));
    int spin = value;
    float fvalue = 0.0f;
    char textValue[RAYGUI_VALUEBOX_MAX_CHARS + 1] = { 0 };
    uint8_t which = fin_u8(&in);

    fuzz_reset_input();
    for (int frame = 0; frame < 32 && in.n; frame++)
    {
        fuzz_frame_events(&in, 8);
        BeginDrawing();
        switch (which % 3)
        {
            case 0: GuiValueBox((Rectangle){ 100, 20, 200, 30 }, "Value ", &value, minValue, maxValue, true); break;
            case 1: GuiSpinner((Rectangle){ 100, 20, 200, 30 }, "Spin ", &spin, minValue, maxValue, true); break;
            case 2: GuiValueBoxFloat((Rectangle){ 100, 20, 200, 30 }, "Float ", textValue, &fvalue, true); break;
        }
        EndDrawing();
    }
    fuzz_reset_input();
    return 0;
}
