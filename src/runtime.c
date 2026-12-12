#include "h2_sdk.h"
#include "h2_string.h"

typedef struct {
    uint32_t reserved[2];
    void *(*allocate)(size_t);
    void (*release)(void *);
    void *(*allocate_zeroed)(size_t, size_t);
    void *(*resize)(void *, size_t);
} Heap;

typedef struct {
    uint8_t reserved_00[0x4c];
    void (*read_clock)(int[7]);
    uint8_t reserved_50[0x7c - 0x50];
    uint16_t *(*draw_buffer)(void);
    uint8_t reserved_80[8];
    void (*present)(int left, int top, int right, int bottom);
} Kernel;

typedef struct {
    uint32_t reserved;
    const H2Gui *gui;
    const H2Files *files;
    uint32_t reserved_0c;
    const Heap *heap;
    uint32_t reserved_14;
    const Kernel *kernel;
} Services;

static const volatile Services *const services = (const volatile Services *)0x81c30000u;
static H2Firmware firmware;

extern char __h2_bss_start[], __h2_bss_end[];

#define CHECK_OFFSET(type, member, offset) \
    _Static_assert(offsetof(type, member) == (offset), #type "." #member " ABI offset")
_Static_assert(sizeof(void *) == 4, "H2 requires the MIPS o32 ABI");
_Static_assert(sizeof(H2Control) == 0x28 && sizeof(H2Dialog) == 0x30, "H2 dialog ABI");
_Static_assert(sizeof(H2Find) == 0x248, "H2 find record size");
_Static_assert(sizeof(H2Message) == 0x1c && sizeof(H2MainWindow) == 0x34, "H2 window ABI");
_Static_assert(sizeof(H2Rect) == 0x10 && sizeof(H2Point) == 8, "H2 geometry ABI");
_Static_assert(sizeof(H2MenuItem) == 0x28, "H2 menu item ABI");
CHECK_OFFSET(H2MenuItem, type_data, 0x20);
CHECK_OFFSET(H2Message, wparam, 0x08);
CHECK_OFFSET(H2Message, time, 0x10);
CHECK_OFFSET(H2MainWindow, procedure, 0x18);
CHECK_OFFSET(H2MainWindow, bounds, 0x1c);
CHECK_OFFSET(H2MainWindow, data, 0x30);
CHECK_OFFSET(H2Gui, get_message, 0x030);
CHECK_OFFSET(H2Gui, peek_post_message, 0x038);
CHECK_OFFSET(H2Gui, send_notify_message, 0x044);
CHECK_OFFSET(H2Gui, broadcast_message, 0x048);
CHECK_OFFSET(H2Gui, empty_messages, 0x05c);
CHECK_OFFSET(H2Gui, create_menu, 0x1f4);
CHECK_OFFSET(H2Gui, create_popup_menu, 0x1f8);
CHECK_OFFSET(H2Gui, insert_menu_item, 0x200);
CHECK_OFFSET(H2Gui, remove_menu_item, 0x204);
CHECK_OFFSET(H2Gui, delete_menu_item, 0x208);
CHECK_OFFSET(H2Gui, destroy_menu, 0x20c);
CHECK_OFFSET(H2Gui, is_menu, 0x210);
CHECK_OFFSET(H2Gui, set_menu, 0x214);
CHECK_OFFSET(H2Gui, get_menu, 0x218);
CHECK_OFFSET(H2Gui, draw_menu_bar, 0x21c);
CHECK_OFFSET(H2Gui, get_menu_item_count, 0x230);
CHECK_OFFSET(H2Gui, get_menu_item_id, 0x234);
CHECK_OFFSET(H2Gui, get_background_mode, 0x320);
CHECK_OFFSET(H2Gui, set_background_mode, 0x32c);
CHECK_OFFSET(H2Gui, get_tab_stop, 0x334);
CHECK_OFFSET(H2Gui, set_tab_stop, 0x338);
CHECK_OFFSET(H2Gui, get_brush_color, 0x340);
CHECK_OFFSET(H2Gui, get_pen_type, 0x344);
CHECK_OFFSET(H2Gui, get_brush_type, 0x348);
CHECK_OFFSET(H2Gui, set_brush_color, 0x350);
CHECK_OFFSET(H2Gui, set_pen_type, 0x354);
CHECK_OFFSET(H2Gui, set_brush_type, 0x358);
CHECK_OFFSET(H2Gui, set_pixel_rgb, 0x360);
CHECK_OFFSET(H2Gui, get_pixel_rgb, 0x368);
CHECK_OFFSET(H2Gui, exclude_clip_rect, 0x3cc);
CHECK_OFFSET(H2Gui, include_clip_rect, 0x3d0);
CHECK_OFFSET(H2Gui, intersect_clip_rect, 0x3d4);
CHECK_OFFSET(H2Gui, fill_box, 0x400);
CHECK_OFFSET(H2Gui, bit_blt, 0x40c);
CHECK_OFFSET(H2Gui, stretch_blt, 0x410);
CHECK_OFFSET(H2Gui, get_system_font, 0x494);
CHECK_OFFSET(H2Gui, get_current_font, 0x498);
CHECK_OFFSET(H2Gui, select_font, 0x49c);
CHECK_OFFSET(H2Gui, get_font_height, 0x4c4);
CHECK_OFFSET(H2Gui, get_max_font_width, 0x4c8);
CHECK_OFFSET(H2Gui, get_text_character_extra, 0x4d0);
CHECK_OFFSET(H2Gui, get_text_above_line_extra, 0x4d4);
CHECK_OFFSET(H2Gui, set_text_above_line_extra, 0x4d8);
CHECK_OFFSET(H2Gui, get_text_below_line_extra, 0x4dc);
CHECK_OFFSET(H2Gui, set_text_below_line_extra, 0x4e0);
CHECK_OFFSET(H2Gui, has_pending_message, 0x034);
CHECK_OFFSET(H2Gui, post_message, 0x03c);
CHECK_OFFSET(H2Gui, post_quit_message, 0x04c);
CHECK_OFFSET(H2Gui, translate_message, 0x050);
CHECK_OFFSET(H2Gui, dispatch_message, 0x054);
CHECK_OFFSET(H2Gui, discard_messages, 0x058);
CHECK_OFFSET(H2Gui, exclude_window_style, 0x074);
CHECK_OFFSET(H2Gui, include_window_style, 0x078);
CHECK_OFFSET(H2Gui, create_main_window, 0x07c);
CHECK_OFFSET(H2Gui, destroy_main_window, 0x080);
CHECK_OFFSET(H2Gui, default_main_window_proc, 0x084);
CHECK_OFFSET(H2Gui, default_control_proc, 0x088);
CHECK_OFFSET(H2Gui, update_window, 0x08c);
CHECK_OFFSET(H2Gui, show_window, 0x090);
CHECK_OFFSET(H2Gui, is_window_enabled, 0x098);
CHECK_OFFSET(H2Gui, get_client_rect, 0x09c);
CHECK_OFFSET(H2Gui, get_window_background, 0x0a0);
CHECK_OFFSET(H2Gui, set_window_background, 0x0a4);
CHECK_OFFSET(H2Gui, get_window_style, 0x0a8);
CHECK_OFFSET(H2Gui, get_window_extended_style, 0x0ac);
CHECK_OFFSET(H2Gui, get_window_data, 0x0b0);
CHECK_OFFSET(H2Gui, set_window_data, 0x0b4);
CHECK_OFFSET(H2Gui, get_window_data2, 0x0b8);
CHECK_OFFSET(H2Gui, set_window_data2, 0x0bc);
CHECK_OFFSET(H2Gui, get_window_caption, 0x0c8);
CHECK_OFFSET(H2Gui, set_window_caption, 0x0cc);
CHECK_OFFSET(H2Gui, get_window_proc, 0x0d0);
CHECK_OFFSET(H2Gui, set_window_proc, 0x0d4);
CHECK_OFFSET(H2Gui, invalidate_rect, 0x0d8);
CHECK_OFFSET(H2Gui, begin_paint, 0x0dc);
CHECK_OFFSET(H2Gui, end_paint, 0x0e0);
CHECK_OFFSET(H2Gui, client_width_to_window_width, 0x0e4);
CHECK_OFFSET(H2Gui, client_height_to_window_height, 0x0e8);
CHECK_OFFSET(H2Gui, client_to_screen, 0x0ec);
CHECK_OFFSET(H2Gui, screen_to_client, 0x0f0);
CHECK_OFFSET(H2Gui, window_to_screen, 0x0f4);
CHECK_OFFSET(H2Gui, screen_to_window, 0x0f8);
CHECK_OFFSET(H2Gui, is_main_window, 0x0fc);
CHECK_OFFSET(H2Gui, is_control, 0x100);
CHECK_OFFSET(H2Gui, is_window, 0x104);
CHECK_OFFSET(H2Gui, get_parent, 0x108);
CHECK_OFFSET(H2Gui, is_window_visible, 0x10c);
CHECK_OFFSET(H2Gui, get_window_rect, 0x110);
CHECK_OFFSET(H2Gui, get_hosting, 0x114);
CHECK_OFFSET(H2Gui, get_first_hosted, 0x118);
CHECK_OFFSET(H2Gui, get_next_hosted, 0x11c);
CHECK_OFFSET(H2Gui, get_window_text_length, 0x120);
CHECK_OFFSET(H2Gui, get_window_text, 0x124);
CHECK_OFFSET(H2Gui, set_window_text, 0x128);
CHECK_OFFSET(H2Gui, set_focus, 0x12c);
CHECK_OFFSET(H2Gui, get_focus, 0x130);
CHECK_OFFSET(H2Gui, get_focus_child, 0x134);
CHECK_OFFSET(H2Gui, set_active_window, 0x138);
CHECK_OFFSET(H2Gui, get_active_window, 0x13c);
CHECK_OFFSET(H2Gui, set_capture, 0x140);
CHECK_OFFSET(H2Gui, get_capture, 0x144);
CHECK_OFFSET(H2Gui, release_capture, 0x148);
CHECK_OFFSET(H2Gui, move_window, 0x14c);
CHECK_OFFSET(H2Gui, release_main_window, 0x174);
CHECK_OFFSET(H2Gui, get_window_element_color, 0x17c);
CHECK_OFFSET(H2Gui, get_class_name, 0x190);
CHECK_OFFSET(H2Gui, create_control, 0x19c);
CHECK_OFFSET(H2Gui, destroy_control, 0x1a0);
CHECK_OFFSET(H2Gui, create_dialog_window, 0x25c);
CHECK_OFFSET(H2Gui, destroy_dialog_window, 0x260);
CHECK_OFFSET(H2Gui, get_background_color, 0x31c);
CHECK_OFFSET(H2Gui, get_text_color, 0x324);
CHECK_OFFSET(H2Gui, get_dc_capability, 0x2f4);
CHECK_OFFSET(H2Gui, get_window_dc, 0x2f8);
CHECK_OFFSET(H2Gui, get_client_dc, 0x2fc);
CHECK_OFFSET(H2Gui, release_dc, 0x300);
CHECK_OFFSET(H2Gui, create_compatible_dc, 0x304);
CHECK_OFFSET(H2Gui, delete_compatible_dc, 0x308);
CHECK_OFFSET(H2Gui, get_pen_color, 0x33c);
CHECK_OFFSET(H2Gui, set_pen_color, 0x34c);
CHECK_OFFSET(H2Gui, set_pixel, 0x35c);
CHECK_OFFSET(H2Gui, get_pixel, 0x364);
CHECK_OFFSET(H2Gui, rgb_to_pixel, 0x36c);
CHECK_OFFSET(H2Gui, line_to, 0x370);
CHECK_OFFSET(H2Gui, move_to, 0x374);
CHECK_OFFSET(H2Gui, polyline, 0x378);
CHECK_OFFSET(H2Gui, circle, 0x37c);
CHECK_OFFSET(H2Gui, rectangle, 0x380);
CHECK_OFFSET(H2Gui, get_map_mode, 0x394);
CHECK_OFFSET(H2Gui, get_viewport_extent, 0x398);
CHECK_OFFSET(H2Gui, get_viewport_origin, 0x39c);
CHECK_OFFSET(H2Gui, get_window_extent, 0x3a0);
CHECK_OFFSET(H2Gui, get_window_origin, 0x3a4);
CHECK_OFFSET(H2Gui, set_map_mode, 0x3a8);
CHECK_OFFSET(H2Gui, set_viewport_extent, 0x3ac);
CHECK_OFFSET(H2Gui, set_viewport_origin, 0x3b0);
CHECK_OFFSET(H2Gui, set_window_extent, 0x3b4);
CHECK_OFFSET(H2Gui, set_window_origin, 0x3b8);
CHECK_OFFSET(H2Gui, screen_to_logical, 0x3bc);
CHECK_OFFSET(H2Gui, logical_to_screen, 0x3c0);
CHECK_OFFSET(H2Gui, device_to_logical, 0x3c4);
CHECK_OFFSET(H2Gui, logical_to_device, 0x3c8);
CHECK_OFFSET(H2Gui, select_clip_rect, 0x3d8);
CHECK_OFFSET(H2Gui, get_clip_rect, 0x3e0);
CHECK_OFFSET(H2Gui, point_visible, 0x3e4);
CHECK_OFFSET(H2Gui, rect_visible, 0x3e8);
CHECK_OFFSET(H2Gui, blit_box, 0x3f8);
CHECK_OFFSET(H2Gui, set_rect, 0x424);
CHECK_OFFSET(H2Gui, empty_rect, 0x428);
CHECK_OFFSET(H2Gui, copy_rect, 0x42c);
CHECK_OFFSET(H2Gui, is_rect_empty, 0x430);
CHECK_OFFSET(H2Gui, equal_rect, 0x434);
CHECK_OFFSET(H2Gui, normalize_rect, 0x438);
CHECK_OFFSET(H2Gui, intersect_rect, 0x43c);
CHECK_OFFSET(H2Gui, is_rect_covered, 0x440);
CHECK_OFFSET(H2Gui, rects_intersect, 0x444);
CHECK_OFFSET(H2Gui, union_rect, 0x448);
CHECK_OFFSET(H2Gui, bound_rect, 0x44c);
CHECK_OFFSET(H2Gui, subtract_rect, 0x450);
CHECK_OFFSET(H2Gui, offset_rect, 0x454);
CHECK_OFFSET(H2Gui, inflate_rect, 0x458);
CHECK_OFFSET(H2Gui, inflate_rect_to_point, 0x45c);
CHECK_OFFSET(H2Gui, point_in_rect, 0x460);
CHECK_OFFSET(H2Files, clear_error, 0x20);
CHECK_OFFSET(H2Files, flush, 0x70);
CHECK_OFFSET(H2Find, name, 0x12);
CHECK_OFFSET(H2Find, reserved, 0x21c);
CHECK_OFFSET(Services, gui, 0x04);
CHECK_OFFSET(Services, files, 0x08);
CHECK_OFFSET(Services, heap, 0x10);
CHECK_OFFSET(Services, kernel, 0x18);
CHECK_OFFSET(H2Gui, send_message, 0x040);
CHECK_OFFSET(H2Gui, enable_window, 0x094);
CHECK_OFFSET(H2Gui, set_timer, 0x1a4);
CHECK_OFFSET(H2Gui, kill_timer, 0x1a8);
CHECK_OFFSET(H2Gui, is_timer_installed, 0x1ac);
CHECK_OFFSET(H2Gui, reset_timer, 0x1b0);
CHECK_OFFSET(H2Gui, get_tick_count, 0x1b4);
CHECK_OFFSET(H2Gui, dialog_box, 0x264);
CHECK_OFFSET(H2Gui, end_dialog, 0x268);
CHECK_OFFSET(H2Gui, default_dialog_proc, 0x270);
CHECK_OFFSET(H2Gui, get_dialog_control_id, 0x278);
CHECK_OFFSET(H2Gui, get_dialog_item, 0x27c);
CHECK_OFFSET(H2Gui, send_dialog_item_message, 0x294);
CHECK_OFFSET(H2Gui, message_box, 0x2ac);
CHECK_OFFSET(H2Gui, set_background_color, 0x328);
CHECK_OFFSET(H2Gui, set_text_color, 0x330);
CHECK_OFFSET(H2Gui, text_extent, 0x4cc);
CHECK_OFFSET(H2Gui, text_out, 0x4e4);
CHECK_OFFSET(H2Gui, get_last_text_position, 0x4e8);
CHECK_OFFSET(H2Files, eof, 0x18);
CHECK_OFFSET(H2Files, error, 0x1c);
CHECK_OFFSET(H2Files, open, 0x00);
CHECK_OFFSET(H2Files, close, 0x04);
CHECK_OFFSET(H2Files, read, 0x08);
CHECK_OFFSET(H2Files, write, 0x0c);
CHECK_OFFSET(H2Files, seek, 0x10);
CHECK_OFFSET(H2Files, tell, 0x14);
CHECK_OFFSET(H2Files, remove, 0x24);
CHECK_OFFSET(H2Files, rename, 0x28);
CHECK_OFFSET(H2Files, change_directory, 0x2c);
CHECK_OFFSET(H2Files, make_directory, 0x30);
CHECK_OFFSET(H2Files, remove_directory, 0x34);
CHECK_OFFSET(H2Files, find_first, 0x3c);
CHECK_OFFSET(H2Files, find_next, 0x40);
CHECK_OFFSET(H2Files, find_close, 0x44);
CHECK_OFFSET(H2Files, get_disk_space, 0x48);
CHECK_OFFSET(H2Files, get_cwd_without_drive, 0x4c);
CHECK_OFFSET(H2Files, get_cwd, 0x50);
CHECK_OFFSET(H2Files, sync, 0x60);
CHECK_OFFSET(H2Files, access, 0x6c);
CHECK_OFFSET(H2Files, sd_present, 0x7c);
CHECK_OFFSET(Heap, allocate, 0x08);
CHECK_OFFSET(Heap, release, 0x0c);
CHECK_OFFSET(Heap, allocate_zeroed, 0x10);
CHECK_OFFSET(Heap, resize, 0x14);
CHECK_OFFSET(Kernel, read_clock, 0x4c);
CHECK_OFFSET(Kernel, draw_buffer, 0x7c);
CHECK_OFFSET(Kernel, present, 0x88);

int h2_entry(void)
{
    uintptr_t gui = (uintptr_t)services->gui;
    uintptr_t files = (uintptr_t)services->files;
    uintptr_t heap = (uintptr_t)services->heap;
    uintptr_t kernel = (uintptr_t)services->kernel;
    H2Firmware board;

    if (gui == 0x8068ba30u && files == 0x800d14d0u &&
        heap == 0x800d19f4u && kernel == 0x800d1574u)
        board = H2_V320_NAND;
    else if (gui == 0x8067a9a0u && files == 0x800d7240u &&
             heap == 0x800d7764u && kernel == 0x800d72e4u)
        board = H2_V320_EMMC;
    else
        return -1;

    memset(__h2_bss_start, 0, (uintptr_t)__h2_bss_end - (uintptr_t)__h2_bss_start);
    firmware = board;
    return h2_main();
}

const H2Files *h2_files(void)
{
    return services->files;
}

H2Firmware h2_firmware(void)
{
    return firmware;
}

uintptr_t h2_service_entry(H2Service service, unsigned offset)
{
    static const uint16_t end_offsets[] = {
        [H2_SERVICE_GUI / 4] = 0xb50,
        [H2_SERVICE_FILES / 4] = 0x8c,
        [H2_SERVICE_MEDIA / 4] = 0x1ac,
        [H2_SERVICE_HEAP / 4] = 0x30,
        [H2_SERVICE_KERNEL / 4] = 0x424,
        [H2_SERVICE_DISPLAY / 4] = 0x5c,
        [H2_SERVICE_INPUT / 4] = 0x3c,
        [H2_SERVICE_OS2 / 4] = 0x54,
    };
    unsigned prefix_offset = (unsigned)service;
    unsigned index = prefix_offset / 4;
    if ((prefix_offset | offset) & 3u || index >= sizeof(end_offsets) / sizeof(end_offsets[0]) ||
        offset >= end_offsets[index] || (service == H2_SERVICE_DISPLAY && offset < 0x10))
        return 0;

    uintptr_t table = *(const volatile uintptr_t *)(0x81c30000u + prefix_offset);
    return table ? *(const volatile uintptr_t *)(table + offset) : 0;
}

enum { HEAP_ALLOCATION_LIMIT = 32u * 1024u * 1024u };

void *h2_malloc(size_t bytes)
{
    return bytes && bytes < HEAP_ALLOCATION_LIMIT ? services->heap->allocate(bytes) : NULL;
}

void *h2_calloc(size_t count, size_t element_size)
{
    if (!count || !element_size || element_size >= HEAP_ALLOCATION_LIMIT)
        return NULL;
    /* The firmware rounds element sizes of three or more bytes to 32 bytes. */
    size_t stride = element_size <= 2 ? element_size : (element_size + 31u) & ~31u;
    if (count > (HEAP_ALLOCATION_LIMIT - 1u) / stride)
        return NULL;
    return services->heap->allocate_zeroed(count, element_size);
}

void *h2_realloc(void *pointer, size_t bytes)
{
    if (!bytes) {
        h2_free(pointer);
        return NULL;
    }
    if (!pointer)
        return h2_malloc(bytes);
    return bytes < HEAP_ALLOCATION_LIMIT ? services->heap->resize(pointer, bytes) : NULL;
}

void h2_free(void *pointer)
{
    if (pointer)
        services->heap->release(pointer);
}

enum { CACHE_LINE_BYTES = 32 };

int h2_code_alloc(H2CodeBuffer *buffer, size_t bytes)
{
    if (!buffer || buffer->allocation || !bytes ||
        bytes > HEAP_ALLOCATION_LIMIT - CACHE_LINE_BYTES)
        return -1;
    void *allocation = h2_malloc(bytes + CACHE_LINE_BYTES - 1u);
    if (!allocation)
        return -1;

    uintptr_t base = (uintptr_t)allocation;
    uintptr_t aligned = (base + CACHE_LINE_BYTES - 1u) & ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
    /* The cache and the BDA must share a MIPS J/JAL region in cached RAM. */
    if (base < 0x80000000u || base >= 0x90000000u || bytes > 0x90000000u - aligned) {
        h2_free(allocation);
        return -1;
    }
    *buffer = (H2CodeBuffer){ .data = (void *)aligned, .size = bytes, .allocation = allocation };
    return 0;
}

int h2_code_sync(const H2CodeBuffer *buffer, size_t offset, size_t bytes)
{
    if (!buffer || !buffer->allocation || offset > buffer->size || bytes > buffer->size - offset)
        return -1;
    if (!bytes)
        return 0;

    uintptr_t start = (uintptr_t)buffer->data + offset;
    uintptr_t first = start & ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
    uintptr_t end = start + bytes;
    __asm__ volatile("sync" ::: "memory");
    for (uintptr_t line = first; line < end; line += CACHE_LINE_BYTES)
        __asm__ volatile("cache 0x15, 0(%0)" :: "r"(line) : "memory");
    __asm__ volatile("sync" ::: "memory");
    for (uintptr_t line = first; line < end; line += CACHE_LINE_BYTES)
        __asm__ volatile("cache 0x10, 0(%0)" :: "r"(line) : "memory");
    __asm__ volatile("sync\n\tnop\n\tnop\n\tnop" ::: "memory");
    return 0;
}

void h2_code_free(H2CodeBuffer *buffer)
{
    if (buffer) {
        h2_free(buffer->allocation);
        *buffer = (H2CodeBuffer){0};
    }
}

int h2_read_clock(H2DateTime *time)
{
    if (!time)
        return -1;
    /* The firmware fills the first seven struct tm fields. */
    int native[7];
    services->kernel->read_clock(native);
    *time = (H2DateTime){
        .year = native[5] + 1900, .month = native[4] + 1, .day = native[3],
        .hour = native[2], .minute = native[1], .second = native[0], .weekday = native[6],
    };
    return 0;
}

uint16_t *h2_framebuffer(void)
{
    return services->kernel->draw_buffer();
}

static int screen_contains(int x, int y, int width, int height)
{
    return x >= 0 && y >= 0 && x < H2_SCREEN_WIDTH && y < H2_SCREEN_HEIGHT &&
           width > 0 && height > 0 && width <= H2_SCREEN_WIDTH - x &&
           height <= H2_SCREEN_HEIGHT - y;
}

int h2_blit_rgb565(int x, int y, int width, int height, const uint16_t *pixels)
{
    if (!pixels || !screen_contains(x, y, width, height))
        return -1;
    uint16_t *row = h2_framebuffer() + y * H2_FRAMEBUFFER_STRIDE + x;
    for (int line = 0; line < height; ++line)
        memcpy(row + line * H2_FRAMEBUFFER_STRIDE, pixels + line * width, width * sizeof(*pixels));
    return 0;
}

int h2_read_rgb565(int x, int y, int width, int height, uint16_t *pixels)
{
    if (!pixels || !screen_contains(x, y, width, height))
        return -1;
    const uint16_t *row = h2_framebuffer() + y * H2_FRAMEBUFFER_STRIDE + x;
    for (int line = 0; line < height; ++line)
        memcpy(pixels + line * width, row + line * H2_FRAMEBUFFER_STRIDE, width * sizeof(*pixels));
    return 0;
}

int h2_present_region(int x, int y, int width, int height)
{
    if (!screen_contains(x, y, width, height))
        return -1;
    int right = x + width - 1;
    int bottom = y + height - 1;
    /* The driver reserves a zero rectangle for its full-screen refresh path. */
    if (!right && !bottom)
        right = 1;
    services->kernel->present(x, y, right, bottom);
    return 0;
}

int h2_present_full(void)
{
    return h2_present_region(0, 0, H2_SCREEN_WIDTH, H2_SCREEN_HEIGHT);
}

/* GCC can emit these symbols even for freestanding C. */
void *memcpy(void *destination, const void *source, size_t size)
{
    unsigned char *out = destination;
    const unsigned char *in = source;
    for (size_t i = 0; i < size; ++i)
        out[i] = in[i];
    return destination;
}

void *memset(void *destination, int value, size_t size)
{
    unsigned char *out = destination;
    for (size_t i = 0; i < size; ++i)
        out[i] = (unsigned char)value;
    return destination;
}

void *memmove(void *destination, const void *source, size_t size)
{
    unsigned char *out = destination;
    const unsigned char *in = source;
    if ((uintptr_t)out <= (uintptr_t)in) {
        for (size_t i = 0; i < size; ++i)
            out[i] = in[i];
    } else {
        while (size) {
            --size;
            out[size] = in[size];
        }
    }
    return destination;
}

int memcmp(const void *left, const void *right, size_t size)
{
    const unsigned char *a = left;
    const unsigned char *b = right;
    for (size_t i = 0; i < size; ++i) {
        if (a[i] != b[i])
            return a[i] - b[i];
    }
    return 0;
}

size_t strlen(const char *text)
{
    size_t length = 0;
    while (text[length])
        ++length;
    return length;
}
