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
