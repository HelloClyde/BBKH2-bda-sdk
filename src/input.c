#include "h2_sdk.h"

typedef struct {
    uint8_t reserved_00[4];
    int (*pointer_x)(void);
    int (*pointer_y)(void);
    uint8_t reserved_0c[4];
    unsigned (*pointer_buttons)(void);
    uint8_t reserved_14[0x10];
    const volatile uint8_t *(*keyboard_state)(void);
} Input;

_Static_assert(offsetof(Input, keyboard_state) == 0x24, "H2 keyboard state slot");
_Static_assert(offsetof(Input, pointer_buttons) == 0x10, "H2 pointer slot");

static const Input *input(void)
{
    return *(const Input *volatile *)0x81c3002cu;
}

int h2_key_down(unsigned scancode)
{
    return scancode < H2_KEY_COUNT && input()->keyboard_state()[scancode] != 0;
}

int h2_read_keys(H2Keys *keys)
{
    if (!keys)
        return -1;
    const volatile uint8_t *state = input()->keyboard_state();
    for (unsigned scan = 0; scan < H2_KEY_COUNT; ++scan)
        keys->down[scan] = state[scan] != 0;
    return 0;
}

int h2_read_pointer(H2Pointer *pointer)
{
    if (!pointer)
        return -1;
    const Input *driver = input();
    *pointer = (H2Pointer){ .x = driver->pointer_x(), .y = driver->pointer_y(),
                            .buttons = driver->pointer_buttons() };
    return 0;
}

/* V3.20 input+04/+08/+10 are snapshots maintained by the GUI loop.
 * In a frame loop use the pen interrupt state and the system calibration
 * routine instead. Sampling may first see a held pen, not the down edge. */
typedef unsigned (*PenState)(void);
typedef void (*PenPosition)(uint16_t *, uint16_t *);
typedef int (*ReadButtons)(uint8_t *);
typedef void (*FinishPolling)(void);

int h2_poll_pointer(H2Pointer *pointer)
{
    enum { PEN_DOWN = 11, PEN_MOVE = 12 };
    if (!pointer)
        return -1;
    *pointer = (H2Pointer){0};
    PenState state = (PenState)h2_service_entry(H2_SERVICE_KERNEL, 0x90);
    PenPosition position = (PenPosition)h2_service_entry(H2_SERVICE_KERNEL, 0xfc);
    if (!state || !position)
        return -1;
    unsigned event = state();
    if (event == PEN_DOWN || event == PEN_MOVE) {
        uint16_t x, y;
        position(&x, &y);
        if (x >= H2_SCREEN_WIDTH || y >= H2_SCREEN_HEIGHT)
            return -1;
        *pointer = (H2Pointer){ .x = x, .y = y, .buttons = H2_POINTER_PRESSED };
    }
    return 0;
}

int h2_poll_keys(H2Keys *keys)
{
    if (h2_read_keys(keys))
        return -1;
    ReadButtons read = (ReadButtons)h2_service_entry(H2_SERVICE_KERNEL, 0x8c);
    if (!read)
        return -1;
    /* The four physical navigation buttons can bypass the GUI scancode
     * table. Keep the two volume controls separate from direction keys. */
    uint8_t buttons[6];
    read(buttons);
    keys->down[H2_KEY_RIGHT] = buttons[0];
    keys->down[H2_KEY_LEFT] = buttons[1];
    keys->down[H2_KEY_ESCAPE] = buttons[4];
    keys->down[H2_KEY_ENTER] = buttons[5];
    return 0;
}

void h2_finish_polling(void)
{
    FinishPolling finish = (FinishPolling)h2_service_entry(H2_SERVICE_KERNEL, 0x380);
    if (finish)
        finish();
}

int h2_decode_touch(uint32_t message, uintptr_t wparam, uintptr_t lparam, H2Touch *touch)
{
    if (!touch || message < H2_MSG_TOUCH_DOWN || message > H2_MSG_TOUCH_MOVE)
        return 0;

    *touch = (H2Touch){
        .message = message,
        .flags = (uint32_t)wparam,
        .x = (int16_t)(uint16_t)lparam,
        .y = (int16_t)(uint16_t)(lparam >> 16),
    };
    return 1;
}

int h2_run_fullscreen(H2WindowProc procedure, uintptr_t init_parameter)
{
    /* The stock dialog creator requires a control template pointer even with zero children. */
    static const H2Control empty_template = {0};
    H2Dialog dialog = {
        .width = H2_SCREEN_WIDTH,
        .height = H2_SCREEN_HEIGHT,
        .caption = "",
        .controls = &empty_template,
    };
    if (!procedure)
        return -1;
    return h2_gui()->dialog_box(&dialog, H2_DESKTOP, procedure, init_parameter);
}
