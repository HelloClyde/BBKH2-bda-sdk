#include "h2_sdk.h"

enum { FIELD_HEIGHT = 224, FALLBACK_SIZE = 26, MAGENTA = 0xf81f, MOVE_TIMER = 1 };

typedef struct {
    uint32_t magic, generation;
    int32_t x, y;
    uint32_t checksum;
} Save;

static const char *const slots[2] = { "B:\\H2SDK0.SAV", "B:\\H2SDK1.SAV" };
static const uint32_t save_magic = 0x31473248u;
static const uint16_t background = 0x1108;
static H2Image sprite;
static H2Audio *click;
static uint32_t generation;
static int x, y, width, height, dragging, save_feedback;

static uint32_t checksum(const Save *save)
{
    return save->magic ^ save->generation ^ (uint32_t)save->x * 16777619u ^ (uint32_t)save->y;
}

static int load_slot(const char *path, Save *save)
{
    const H2Files *fs = h2_files();
    H2File *file = fs->open(path, "rb");
    if (!file)
        return 0;
    int valid = h2_file_size(file) == (int)sizeof(*save) &&
                h2_file_read_exact(file, save, sizeof(*save)) == 0 &&
                save->magic == save_magic && save->checksum == checksum(save) &&
                save->x >= 0 && save->x < H2_SCREEN_WIDTH && save->y >= 0 && save->y < FIELD_HEIGHT;
    return fs->close(file) >= 0 && valid;
}

static int save_position(void)
{
    const H2Files *fs = h2_files();
    Save save = { .magic = save_magic, .generation = generation + 1, .x = x, .y = y };
    save.checksum = checksum(&save);
    H2File *file = fs->open(slots[save.generation & 1u], "wb");
    if (!file)
        return -1;
    int wrote = h2_file_write_exact(file, &save, sizeof(save));
    if (fs->close(file) < 0 || wrote || fs->sync(H2_DRIVE_B) != 0)
        return -1;

    generation = save.generation;
    return 1;
}

static int limit(int position, int maximum)
{
    if (position < 0)
        return 0;
    return position > maximum ? maximum : position;
}

static void draw_sprite(void)
{
    if (sprite.pixels) {
        h2_blit_sprite_scaled(x, y, width, height, &sprite, sprite.alpha ? H2_OPAQUE : MAGENTA);
    } else {
        h2_fill_rect(x, y, width, height, 0x176b);
        h2_fill_rect(x + 4, y + 4, width - 8, height - 8, 0xfec8);
    }
}

static void draw_buttons(void)
{
    uint16_t save_color = save_feedback < 0 ? 0xa800 : save_feedback ? 0x0468 : 0x22cb;
    h2_fill_rect(0, FIELD_HEIGHT, H2_SCREEN_WIDTH, H2_SCREEN_HEIGHT - FIELD_HEIGHT, 0x0844);
    h2_fill_rect(8, FIELD_HEIGHT + 4, 224, 40, save_color);
    h2_fill_rect(248, FIELD_HEIGHT + 4, 224, 40, 0x7148);

    h2_fill_rect(110, 238, 20, 20, 0xffff);
    h2_fill_rect(114, 238, 12, 6, save_color);
    h2_fill_rect(114, 250, 12, 6, save_color);
    uint16_t *frame = h2_framebuffer();
    for (int i = 0; i < 16; ++i) {
        uint16_t *row = frame + (240 + i) * H2_FRAMEBUFFER_STRIDE;
        row[352 + i] = row[353 + i] = 0xffff;
        row[368 - i] = row[367 - i] = 0xffff;
    }
    h2_text_draw(140, 240, 0xffff, save_color, "存档");
    h2_text_draw(381, 240, 0xffff, 0x7148, "退出");
}

static void draw_frame(void)
{
    h2_fill_rect(0, 0, H2_SCREEN_WIDTH, FIELD_HEIGHT, background);
    draw_sprite();
    draw_buttons();
    h2_present_full();
}

static void move_sprite(int touch_x, int touch_y)
{
    int next_x = limit(touch_x - width / 2, H2_SCREEN_WIDTH - width);
    int next_y = limit(touch_y - height / 2, FIELD_HEIGHT - height);
    if (next_x == x && next_y == y)
        return;

    int left = x < next_x ? x : next_x;
    int top = y < next_y ? y : next_y;
    int right = (x > next_x ? x : next_x) + width;
    int bottom = (y > next_y ? y : next_y) + height;
    h2_fill_rect(x, y, width, height, background);
    x = next_x;
    y = next_y;
    draw_sprite();
    h2_present_region(left, top, right - left, bottom - top);
}

static void play_click(void)
{
    h2_audio_stop(click);
    h2_audio_play(click);
}

static int game_proc(H2Window window, uint32_t message, uintptr_t wparam, uintptr_t lparam)
{
    const H2Gui *gui = h2_gui();
    if (message == H2_MSG_INITDIALOG) {
        draw_frame();
        gui->set_timer(window, MOVE_TIMER, 30);
        return 1;
    }
    if (message == H2_MSG_PAINT) {
        gui->default_dialog_proc(window, message, wparam, lparam);
        draw_frame();
        return 0;
    }
    if (message == H2_MSG_CLOSE || (message == H2_MSG_KEYDOWN && wparam == H2_KEY_ESCAPE)) {
        gui->kill_timer(window, MOVE_TIMER);
        gui->end_dialog(window, H2_IDCANCEL);
        return 0;
    }
    if (message == H2_MSG_KEYDOWN && wparam == H2_KEY_SPACE) {
        play_click();
        return 0;
    }
    if (message == H2_MSG_TIMER && wparam == MOVE_TIMER) {
        H2Keys keys;
        h2_read_keys(&keys);
        int dx = keys.down[H2_KEY_RIGHT] - keys.down[H2_KEY_LEFT];
        int dy = keys.down[H2_KEY_DOWN] - keys.down[H2_KEY_UP];
        if (dx || dy)
            move_sprite(x + width / 2 + 4 * dx, y + height / 2 + 4 * dy);
        return 0;
    }

    H2Touch touch;
    if (h2_decode_touch(message, wparam, lparam, &touch)) {
        if (touch.message == H2_MSG_TOUCH_DOWN || touch.message == H2_MSG_TOUCH_DOUBLE) {
            dragging = touch.y < FIELD_HEIGHT;
            if (dragging) {
                move_sprite(touch.x, touch.y);
            } else if (touch.x < H2_SCREEN_WIDTH / 2) {
                save_feedback = save_position();
                if (save_feedback > 0)
                    play_click();
                draw_buttons();
                h2_present_region(0, FIELD_HEIGHT, H2_SCREEN_WIDTH, H2_SCREEN_HEIGHT - FIELD_HEIGHT);
            } else {
                gui->kill_timer(window, MOVE_TIMER);
                gui->end_dialog(window, H2_IDCANCEL);
            }
        } else if (touch.message == H2_MSG_TOUCH_MOVE && dragging) {
            move_sprite(touch.x, touch.y);
        } else if (touch.message == H2_MSG_TOUCH_UP) {
            dragging = 0;
        }
        return 0;
    }
    return gui->default_dialog_proc(window, message, wparam, lparam);
}

int h2_main(void)
{
    const H2Files *fs = h2_files();
    if (fs->sd_present()) {
        const char *click_path = "C:\\程序\\H2CLICK.WAV";
        if (fs->access(click_path, 0) == 0)
            click = h2_audio_open_file(click_path);
        if (h2_image_load("C:\\程序\\H2DEMO.PNG", &sprite))
            h2_image_load_bmp("C:\\程序\\H2DEMO.BMP", &sprite);
        if (sprite.width > H2_SCREEN_WIDTH || sprite.height > FIELD_HEIGHT)
            h2_image_free(&sprite);
    }
    width = sprite.pixels ? sprite.width : FALLBACK_SIZE;
    height = sprite.pixels ? sprite.height : FALLBACK_SIZE;

    Save first, second;
    int first_valid = load_slot(slots[0], &first);
    int second_valid = load_slot(slots[1], &second);
    if (first_valid || second_valid) {
        const Save *latest = !first_valid || (second_valid && (int32_t)(second.generation - first.generation) > 0)
                           ? &second : &first;
        generation = latest->generation;
        x = limit(latest->x, H2_SCREEN_WIDTH - width);
        y = limit(latest->y, FIELD_HEIGHT - height);
    } else {
        x = (H2_SCREEN_WIDTH - width) / 2;
        y = (FIELD_HEIGHT - height) / 2;
    }
    int result = h2_run_fullscreen(game_proc, 0);
    h2_audio_stop(click);
    h2_audio_close(click);
    h2_image_free(&sprite);
    return result;
}
