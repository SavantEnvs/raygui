// Shared helpers for the raygui fuzz harnesses.
//
// raygui is a single-header library on top of raylib. raylib is built with PLATFORM_MEMORY (headless,
// software renderer), so every control really draws. User input reaches raygui only through raylib's
// input getters; the harnesses feed it with raylib's public PlayAutomationEvent() (keys, mouse).
// raylib has no public way to queue typed characters, so the harness uses raygui's own input hook,
// GUI_INPUT_KEY (the codepoint source of GuiTextBox/GuiValueBox*), to read them from a queue filled
// from the input. raygui consumes at most one codepoint per control per frame.
#ifndef RAYGUI_FUZZ_COMMON_H
#define RAYGUI_FUZZ_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "raylib.h"

static int fuzz_chars[64];
static int fuzz_char_count = 0;
static int fuzz_char_pos = 0;

static int FuzzGetCharPressed(void)
{
    if (fuzz_char_pos < fuzz_char_count) return fuzz_chars[fuzz_char_pos++];
    return 0;
}
#define GUI_INPUT_KEY FuzzGetCharPressed()

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

// AutomationEvent type values (rcore.c's private AutomationEventType enum).
enum { EV_KEY_UP = 1, EV_KEY_DOWN = 2, EV_MOUSE_UP = 5, EV_MOUSE_DOWN = 6, EV_MOUSE_POS = 7, EV_WHEEL = 8 };

// Byte cursor over the fuzz input.
typedef struct { const uint8_t *p; size_t n; } FuzzIn;

static uint8_t fin_u8(FuzzIn *in) { if (!in->n) return 0; in->n--; return *in->p++; }
static uint16_t fin_u16(FuzzIn *in) { uint16_t a = fin_u8(in); return (uint16_t)(a | (fin_u8(in) << 8)); }

static const int fuzz_keys[] = {
    KEY_BACKSPACE, KEY_DELETE, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_HOME, KEY_END, KEY_ENTER,
    KEY_KP_ENTER, KEY_TAB, KEY_ESCAPE, KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL, KEY_LEFT_SHIFT, KEY_V,
    KEY_C, KEY_X, KEY_A, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_SPACE, KEY_MINUS, KEY_KP_SUBTRACT,
};

static void fuzz_init_window(void)
{
    SetTraceLogLevel(LOG_NONE);
    InitWindow(640, 480, "raygui-fuzz");
}

// Release every key and button so one input's state never leaks into the next.
static void fuzz_reset_input(void)
{
    for (size_t i = 0; i < sizeof(fuzz_keys)/sizeof(fuzz_keys[0]); i++)
        PlayAutomationEvent((AutomationEvent){ .frame = 0, .type = EV_KEY_UP, .params = { fuzz_keys[i] } });
    for (int b = 0; b < 3; b++)
        PlayAutomationEvent((AutomationEvent){ .frame = 0, .type = EV_MOUSE_UP, .params = { b } });
    PlayAutomationEvent((AutomationEvent){ .frame = 0, .type = EV_MOUSE_POS, .params = { 0, 0 } });
    // Two empty frames roll current->previous key/button state.
    for (int i = 0; i < 2; i++) { BeginDrawing(); EndDrawing(); }
    fuzz_char_count = fuzz_char_pos = 0;
    // raygui keeps per-process control state in file-scope statics (visible here: this TU holds the
    // implementation). Reset it so each input's result depends only on that input.
    textBoxCursorIndex = 0;
    autoCursorCounter = 0;
    guiControlExclusiveMode = false;
    guiControlExclusiveRec = (Rectangle){ 0 };
    guiState = STATE_NORMAL;
    guiLocked = false;
    guiAlpha = 1.0f;
    guiTooltip = false;
    guiTooltipPtr = NULL;
}

// Restore the style a fresh process starts with. GuiLoadStyleDefault() alone sets only the properties
// it lists: others an input can set (TEXTBOX/TEXT_READONLY, DEFAULT/TEXT_WRAP_MODE, any id a loaded
// .rgs names) would leak into the next input. A fresh process starts from an all-zero guiStyle that
// the first GuiGetStyle() fills with GuiLoadStyleDefault(); this does the same. It also unloads a
// font a style loaded.
static void fuzz_reset_style(void)
{
    memset(guiStyle, 0, sizeof(guiStyle));
    GuiLoadStyleDefault();
}

// Consume up to `max` events for one frame from the input: keys, typed chars, mouse.
static void fuzz_frame_events(FuzzIn *in, int max)
{
    if (fuzz_char_pos >= fuzz_char_count) fuzz_char_count = fuzz_char_pos = 0;
    int nev = fin_u8(in) % (max + 1);
    for (int i = 0; i < nev && in->n; i++)
    {
        uint8_t op = fin_u8(in);
        switch (op % 7)
        {
            case 0: PlayAutomationEvent((AutomationEvent){ .type = EV_KEY_DOWN,
                        .params = { fuzz_keys[fin_u8(in) % (sizeof(fuzz_keys)/sizeof(fuzz_keys[0]))] } }); break;
            case 1: PlayAutomationEvent((AutomationEvent){ .type = EV_KEY_UP,
                        .params = { fuzz_keys[fin_u8(in) % (sizeof(fuzz_keys)/sizeof(fuzz_keys[0]))] } }); break;
            case 2: case 3: {
                // Typed character: ASCII most of the time, any Unicode codepoint otherwise.
                int cp = fin_u8(in);
                if (cp >= 0xf0) cp = (int)(fin_u16(in) | ((unsigned)(cp & 0x0f) << 16));
                if (fuzz_char_count < (int)(sizeof(fuzz_chars)/sizeof(fuzz_chars[0]))) fuzz_chars[fuzz_char_count++] = cp;
            } break;
            case 4: { int x = fin_u16(in) % 700, y = fin_u16(in) % 520;
                PlayAutomationEvent((AutomationEvent){ .type = EV_MOUSE_POS, .params = { x, y } }); } break;
            case 5: PlayAutomationEvent((AutomationEvent){ .type = (op & 0x80) ? EV_MOUSE_UP : EV_MOUSE_DOWN,
                        .params = { fin_u8(in) % 3 } }); break;
            case 6: PlayAutomationEvent((AutomationEvent){ .type = EV_WHEEL,
                        .params = { 0, (int)(int8_t)fin_u8(in) } }); break;
        }
    }
}

#endif
