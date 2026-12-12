#ifndef H2_SDK_H
#define H2_SDK_H

#include <stddef.h>
#include <stdint.h>
#include "h2_abi.h"

#define H2_SCREEN_WIDTH 480
#define H2_SCREEN_HEIGHT 272
#define H2_FRAMEBUFFER_STRIDE 480  /* RGB565 pixels per row */
#define H2_FRAMEBUFFER_PITCH 960   /* bytes per row */

typedef uint32_t H2Window;
typedef uint32_t H2DC;
typedef uint32_t H2Menu;
typedef int (*H2WindowProc)(H2Window, uint32_t, uintptr_t, uintptr_t);
typedef struct H2File H2File;
typedef struct H2Audio H2Audio;
typedef struct H2Pcm H2Pcm;
typedef struct H2Font H2Font;

typedef struct {
    H2Window window;
    uint32_t message;
    uintptr_t wparam, lparam;
    uint32_t time;
    uint32_t reserved[2];
} H2Message;

typedef struct {
    int x, y;
} H2Point;

typedef struct {
    int left, top, right, bottom;
} H2Rect;

#define H2_DESKTOP ((H2Window)0)
#define H2_SCREEN_DC ((H2DC)0)
#define H2_INVALID_WINDOW ((H2Window)UINT32_MAX)
#define H2_APP_DIRECTORY "A:\\应用\\程序\\"

#define H2_WS_VISIBLE UINT32_C(0x08000000)
#define H2_WS_TABSTOP UINT32_C(0x00010000)
#define H2_WS_CAPTION UINT32_C(0x20000000)
#define H2_WS_DLGFRAME UINT32_C(0x00800000)
#define H2_WS_BORDER UINT32_C(0x00400000)
#define H2_LBS_NOTIFY UINT32_C(0x00000001)
#define H2_WS_VSCROLL UINT32_C(0x00080000)

enum {
    H2_MSG_TOUCH_DOWN = 0x0001,
    H2_MSG_TOUCH_UP = 0x0002,
    H2_MSG_TOUCH_DOUBLE = 0x0003,
    H2_MSG_TOUCH_MOVE = 0x0004,
    H2_MSG_KEYDOWN = 0x0010,
    H2_MSG_KEYUP = 0x0012,
    H2_MSG_CLOSE = 0x0066,
    H2_MSG_PAINT = 0x00b1,
    H2_MSG_COMMAND = 0x0120,
    H2_MSG_INITDIALOG = 0x0123,
    H2_MSG_GETTEXTLENGTH = 0x0132,
    H2_MSG_GETTEXT = 0x0133,
    H2_MSG_SETTEXT = 0x0134,
    H2_MSG_TIMER = 0x0144,
    H2_LB_ADDSTRING = 0xf180,
    H2_LB_RESETCONTENT = 0xf184,
    H2_LB_SETCURSEL = 0xf186,
    H2_LB_GETCURSEL = 0xf188,
};

enum {
    H2_KEY_ESCAPE = 1, H2_KEY_ENTER = 28, H2_KEY_SPACE = 57,
    H2_KEY_UP = 103, H2_KEY_LEFT = 105, H2_KEY_RIGHT = 106, H2_KEY_DOWN = 108,
    H2_KEY_COUNT = 128,
};
enum { H2_MB_OK = 0, H2_MB_YESNO = 2, H2_IDOK = 1, H2_IDCANCEL = 2,
       H2_IDYES = 6, H2_IDNO = 7 };
enum { H2_DRIVE_A, H2_DRIVE_B, H2_DRIVE_SD };
enum { H2_SEEK_SET, H2_SEEK_CUR, H2_SEEK_END };
enum { H2_ATTR_VOLUME = 0x08, H2_ATTR_DIRECTORY = 0x10 };
enum { H2_TOUCH_PRESSED = 0x1000 };
enum { H2_WINDOW_HIDE = 0, H2_WINDOW_SHOW = 0x100 };
enum { H2_PEEK_KEEP = 0, H2_PEEK_REMOVE = 1 };
enum { H2_BACKGROUND_OPAQUE = 0, H2_BACKGROUND_TRANSPARENT = 1 };
enum { H2_MENU_STRING = 0, H2_MENU_BY_POSITION = 0x0400 };
enum { H2_BLIT_COPY = 0 };
enum { H2_MAP_TEXT = 0, H2_MAP_ANISOTROPIC = 1 };
enum {
    H2_DC_COLOR_COUNT, H2_DC_WIDTH, H2_DC_HEIGHT, H2_DC_MAX_X, H2_DC_MAX_Y,
    H2_DC_DEPTH, H2_DC_BYTES_PER_PIXEL,
};

typedef struct {
    const char *class_name;
    uint32_t style;
    int x, y, width, height;
    int id;
    const char *caption;
    uint32_t data, extended_style;
} H2Control;

typedef struct {
    uint32_t style, extended_style;
    int x, y, width, height;
    const char *caption;
    uint32_t icon, menu, control_count;
    const H2Control *controls;
    uint32_t data;
} H2Dialog;

typedef struct {
    uint32_t style, extended_style;
    const char *caption;
    uint32_t menu, icon;
    H2Window owner;
    H2WindowProc procedure;
    H2Rect bounds;  /* Inclusive screen coordinates. */
    uint32_t background_color;
    uintptr_t data;
} H2MainWindow;

typedef struct {
    uint32_t mask, type, state;
    int id;
    H2Menu submenu;
    uintptr_t checked_bitmap, unchecked_bitmap, data, type_data;
    int text_capacity;
} H2MenuItem;

typedef struct {
    uint32_t cursor, size, attributes;
    uint16_t time, date;
    int16_t drive;
    char name[0x20a];
    uint32_t reserved[11];
} H2Find;

typedef struct {
    int width, height;
} H2TextSize;

typedef struct {
    uint32_t total_clusters, free_clusters;
    uint32_t sectors_per_cluster, bytes_per_sector;
} H2DiskSpace;

/* Unknown table entries are kept as padding so every function uses its H2 slot. */
typedef struct {
    uint8_t reserved_000[0x030];
    int (*get_message)(H2Message *, H2Window);
    int (*has_pending_message)(H2Window);
    int (*peek_post_message)(H2Message *, H2Window, uint32_t first, uint32_t last, unsigned flags);
    H2WindowProc post_message;
    H2WindowProc send_message;
    H2WindowProc send_notify_message;
    int (*broadcast_message)(uint32_t message, uintptr_t wparam, uintptr_t lparam);
    int (*post_quit_message)(H2Window);
    int (*translate_message)(H2Message *);
    int (*dispatch_message)(H2Message *);
    int (*discard_messages)(H2Window);
    int (*empty_messages)(H2Window);
    uint8_t reserved_060[0x074 - 0x060];
    int (*exclude_window_style)(H2Window, uint32_t);
    int (*include_window_style)(H2Window, uint32_t);
    H2Window (*create_main_window)(const H2MainWindow *);
    int (*destroy_main_window)(H2Window);
    H2WindowProc default_main_window_proc;
    H2WindowProc default_control_proc;
    void (*update_window)(H2Window, int erase);
    int (*show_window)(H2Window, int command);
    int (*enable_window)(H2Window, int);
    int (*is_window_enabled)(H2Window);
    int (*get_client_rect)(H2Window, H2Rect *);
    uint32_t (*get_window_background)(H2Window);
    uint32_t (*set_window_background)(H2Window, uint32_t);
    uint32_t (*get_window_style)(H2Window);
    uint32_t (*get_window_extended_style)(H2Window);
    uintptr_t (*get_window_data)(H2Window);
    uintptr_t (*set_window_data)(H2Window, uintptr_t);
    uintptr_t (*get_window_data2)(H2Window);
    uintptr_t (*set_window_data2)(H2Window, uintptr_t);
    uint8_t reserved_0c0[8];
    const char *(*get_window_caption)(H2Window);
    int (*set_window_caption)(H2Window, const char *);
    H2WindowProc (*get_window_proc)(H2Window);
    H2WindowProc (*set_window_proc)(H2Window, H2WindowProc);
    int (*invalidate_rect)(H2Window, const H2Rect *, int erase);
    H2DC (*begin_paint)(H2Window);
    void (*end_paint)(H2Window, H2DC);
    int (*client_width_to_window_width)(uint32_t style, int width);
    int (*client_height_to_window_height)(uint32_t style, int height, int has_menu);
    void (*client_to_screen)(H2Window, int *x, int *y);
    void (*screen_to_client)(H2Window, int *x, int *y);
    void (*window_to_screen)(H2Window, int *x, int *y);
    void (*screen_to_window)(H2Window, int *x, int *y);
    int (*is_main_window)(H2Window);
    int (*is_control)(H2Window);
    int (*is_window)(H2Window);
    H2Window (*get_parent)(H2Window);
    int (*is_window_visible)(H2Window);
    int (*get_window_rect)(H2Window, H2Rect *);
    H2Window (*get_hosting)(H2Window window);
    H2Window (*get_first_hosted)(H2Window owner);
    H2Window (*get_next_hosted)(H2Window owner, H2Window previous);
    int (*get_window_text_length)(H2Window);
    int (*get_window_text)(H2Window, char *, int capacity);
    int (*set_window_text)(H2Window, const char *);
    H2Window (*set_focus)(H2Window);
    H2Window (*get_focus)(void);
    H2Window (*get_focus_child)(H2Window);
    H2Window (*set_active_window)(H2Window);
    H2Window (*get_active_window)(void);
    H2Window (*set_capture)(H2Window);
    H2Window (*get_capture)(void);
    void (*release_capture)(void);
    int (*move_window)(H2Window, int x, int y, int width, int height, int redraw);
    uint8_t reserved_150[0x174 - 0x150];
    void (*release_main_window)(H2Window);
    uint8_t reserved_178[4];
    uint32_t (*get_window_element_color)(unsigned element);
    uint8_t reserved_180[0x190 - 0x180];
    const char *(*get_class_name)(H2Window);
    uint8_t reserved_194[8];
    H2Window (*create_control)(const char *class_name, const char *caption,
                               uint32_t style, uint32_t extended_style, int id,
                               int x, int y, int width, int height,
                               H2Window parent, uintptr_t data);
    int (*destroy_control)(H2Window);
    int (*set_timer)(H2Window, unsigned id, int interval_ms);
    int (*kill_timer)(H2Window, unsigned id);
    int (*is_timer_installed)(H2Window, unsigned id);
    int (*reset_timer)(H2Window, unsigned id, int interval_ms);
    uint32_t (*get_tick_count)(void);
    uint8_t reserved_1b8[0x1f4 - 0x1b8];
    H2Menu (*create_menu)(void);
    H2Menu (*create_popup_menu)(const H2MenuItem *);
    uint8_t reserved_1fc[4];
    int (*insert_menu_item)(H2Menu, int item, uint32_t flags, const H2MenuItem *);
    int (*remove_menu_item)(H2Menu, int item, uint32_t flags);
    int (*delete_menu_item)(H2Menu, int item, uint32_t flags);
    int (*destroy_menu)(H2Menu);
    int (*is_menu)(H2Menu);
    H2Menu (*set_menu)(H2Window, H2Menu);
    H2Menu (*get_menu)(H2Window);
    void (*draw_menu_bar)(H2Window);
    uint8_t reserved_220[0x230 - 0x220];
    int (*get_menu_item_count)(H2Menu);
    int (*get_menu_item_id)(H2Menu, int position);
    uint8_t reserved_238[0x25c - 0x238];
    H2Window (*create_dialog_window)(H2Dialog *, H2Window, H2WindowProc);
    int (*destroy_dialog_window)(H2Window);
    int (*dialog_box)(H2Dialog *, H2Window, H2WindowProc, uintptr_t);
    int (*end_dialog)(H2Window, int);
    uint8_t reserved_26c[4];
    H2WindowProc default_dialog_proc;
    uint8_t reserved_274[4];
    int (*get_dialog_control_id)(H2Window);
    H2Window (*get_dialog_item)(H2Window, int);
    uint8_t reserved_280[0x294 - 0x280];
    int (*send_dialog_item_message)(H2Window, int id, uint32_t message, uintptr_t wparam, uintptr_t lparam);
    uint8_t reserved_298[0x2ac - 0x298];
    int (*message_box)(H2Window, const char *, const char *, unsigned);
    uint8_t reserved_2b0[0x2f4 - 0x2b0];
    int (*get_dc_capability)(H2DC, unsigned attribute);
    H2DC (*get_window_dc)(H2Window);
    H2DC (*get_client_dc)(H2Window);
    void (*release_dc)(H2DC);
    H2DC (*create_compatible_dc)(H2DC);
    void (*delete_compatible_dc)(H2DC);
    uint8_t reserved_30c[0x31c - 0x30c];
    uint32_t (*get_background_color)(H2DC);
    int (*get_background_mode)(H2DC);
    uint32_t (*get_text_color)(H2DC);
    uint32_t (*set_background_color)(H2DC, uint32_t);
    int (*set_background_mode)(H2DC, int);
    uint32_t (*set_text_color)(H2DC, uint32_t);
    int (*get_tab_stop)(H2DC);
    int (*set_tab_stop)(H2DC, int);
    uint32_t (*get_pen_color)(H2DC);
    uint32_t (*get_brush_color)(H2DC);
    int (*get_pen_type)(H2DC);
    int (*get_brush_type)(H2DC);
    uint32_t (*set_pen_color)(H2DC, uint32_t);
    uint32_t (*set_brush_color)(H2DC, uint32_t);
    int (*set_pen_type)(H2DC, int);
    int (*set_brush_type)(H2DC, int);
    void (*set_pixel)(H2DC, int x, int y, uint32_t color);
    void (*set_pixel_rgb)(H2DC, int x, int y, int red, int green, int blue);
    uint32_t (*get_pixel)(H2DC, int x, int y);
    void (*get_pixel_rgb)(H2DC, int x, int y, int *red, int *green, int *blue);
    uint32_t (*rgb_to_pixel)(H2DC, uint8_t red, uint8_t green, uint8_t blue);
    void (*line_to)(H2DC, int x, int y);
    void (*move_to)(H2DC, int x, int y);
    void (*polyline)(H2DC, const H2Point *, int count);
    void (*circle)(H2DC, int x, int y, int radius);
    void (*rectangle)(H2DC, int left, int top, int right, int bottom);
    uint8_t reserved_384[0x394 - 0x384];
    int (*get_map_mode)(H2DC);
    void (*get_viewport_extent)(H2DC, H2Point *);
    void (*get_viewport_origin)(H2DC, H2Point *);
    void (*get_window_extent)(H2DC, H2Point *);
    void (*get_window_origin)(H2DC, H2Point *);
    void (*set_map_mode)(H2DC, int mode);
    void (*set_viewport_extent)(H2DC, const H2Point *);
    void (*set_viewport_origin)(H2DC, const H2Point *);
    void (*set_window_extent)(H2DC, const H2Point *);
    void (*set_window_origin)(H2DC, const H2Point *);
    void (*screen_to_logical)(H2DC, H2Point *);
    void (*logical_to_screen)(H2DC, H2Point *);
    void (*device_to_logical)(H2DC, H2Point *);
    void (*logical_to_device)(H2DC, H2Point *);
    void (*exclude_clip_rect)(H2DC, int left, int top, int right, int bottom);
    void (*include_clip_rect)(H2DC, int left, int top, int right, int bottom);
    void (*intersect_clip_rect)(H2DC, const H2Rect *);
    void (*select_clip_rect)(H2DC, const H2Rect *);
    uint8_t reserved_3dc[4];
    void (*get_clip_rect)(H2DC, H2Rect *);
    int (*point_visible)(H2DC, const H2Point *);
    int (*rect_visible)(H2DC, const H2Rect *);
    uint8_t reserved_3ec[0x3f8 - 0x3ec];
    void (*blit_box)(H2DC, int x, int y, int width, int height, const uint16_t *pixels);
    uint8_t reserved_3fc[4];
    void (*fill_box)(H2DC, int x, int y, int width, int height);
    uint8_t reserved_404[8];
    void (*bit_blt)(H2DC source, int sx, int sy, int sw, int sh,
                    H2DC destination, int dx, int dy, uint32_t operation);
    void (*stretch_blt)(H2DC source, int sx, int sy, int sw, int sh,
                        H2DC destination, int dx, int dy, int dw, int dh, uint32_t operation);
    uint8_t reserved_414[0x424 - 0x414];
    void (*set_rect)(H2Rect *, int left, int top, int right, int bottom);
    void (*empty_rect)(H2Rect *);
    void (*copy_rect)(H2Rect *, const H2Rect *);
    int (*is_rect_empty)(const H2Rect *);
    int (*equal_rect)(const H2Rect *, const H2Rect *);
    void (*normalize_rect)(H2Rect *);
    int (*intersect_rect)(H2Rect *, const H2Rect *, const H2Rect *);
    int (*is_rect_covered)(const H2Rect *, const H2Rect *);
    int (*rects_intersect)(const H2Rect *, const H2Rect *);
    int (*union_rect)(H2Rect *, const H2Rect *, const H2Rect *);
    void (*bound_rect)(H2Rect *, const H2Rect *, const H2Rect *);
    int (*subtract_rect)(H2Rect pieces[4], const H2Rect *, const H2Rect *);
    void (*offset_rect)(H2Rect *, int dx, int dy);
    void (*inflate_rect)(H2Rect *, int dx, int dy);
    void (*inflate_rect_to_point)(H2Rect *, int x, int y);
    int (*point_in_rect)(const H2Rect *, int x, int y);
    uint8_t reserved_464[0x494 - 0x464];
    const H2Font *(*get_system_font)(void);
    const H2Font *(*get_current_font)(H2DC);
    const H2Font *(*select_font)(H2DC, const H2Font *);
    uint8_t reserved_4a0[0x4c4 - 0x4a0];
    int (*get_font_height)(H2DC);
    int (*get_max_font_width)(H2DC);
    int (*text_extent)(H2DC, const char *, int length, H2TextSize *);
    int (*get_text_character_extra)(H2DC);
    int (*get_text_above_line_extra)(H2DC);
    int (*set_text_above_line_extra)(H2DC, int);
    int (*get_text_below_line_extra)(H2DC);
    int (*set_text_below_line_extra)(H2DC, int);
    int (*text_out)(H2DC, int x, int y, const char *, int length);
    void (*get_last_text_position)(H2DC, H2Point *);
} H2Gui;

typedef struct {
    H2File *(*open)(const char *, const char *);
    int (*close)(H2File *);
    size_t (*read)(void *, size_t, size_t, H2File *);
    size_t (*write)(const void *, size_t, size_t, H2File *);
    int (*seek)(H2File *, int, int);
    int (*tell)(H2File *);
    int (*eof)(H2File *);
    int (*error)(H2File *);
    void (*clear_error)(H2File *);
    int (*remove)(const char *);
    int (*rename)(const char *, const char *);
    int (*change_directory)(const char *);
    int (*make_directory)(const char *);
    int (*remove_directory)(const char *);
    uint8_t reserved_38[4];
    int (*find_first)(const char *, unsigned, H2Find *);
    int (*find_next)(H2Find *);
    int (*find_close)(H2Find *);
    int (*get_disk_space)(unsigned drive, H2DiskSpace *);
    char *(*get_cwd_without_drive)(char *, int capacity);
    int (*get_cwd)(char *, int capacity);
    uint8_t reserved_54[0x60 - 0x54];
    int (*sync)(int);
    uint8_t reserved_64[8];
    int (*access)(const char *, int);
    int (*flush)(H2File *);
    uint8_t reserved_74[8];
    int (*sd_present)(void);
} H2Files;

typedef enum { H2_V320_NAND, H2_V320_EMMC } H2Firmware;

typedef struct {
    uint32_t message, flags;
    int x, y;
} H2Touch;

typedef struct {
    uint8_t down[H2_KEY_COUNT];
} H2Keys;

typedef struct {
    int x, y;
    unsigned buttons;
} H2Pointer;

enum { H2_POINTER_PRESSED = 4 };

typedef struct {
    int width, height;
    uint16_t *pixels;
    uint8_t *alpha;  /* Optional tightly packed 8-bit opacity, one byte per pixel. */
} H2Image;

typedef struct {
    void *data;
    size_t size;
} H2Blob;

typedef struct {
    uint32_t size;
    int is_directory;
} H2FileStat;

typedef struct {
    uint32_t duration_ms, position_ms;
    uint32_t sample_rate_hz, bit_rate;
    int playing;
} H2AudioInfo;

typedef struct {
    uint64_t written_frames, played_frames;
    size_t queued_frames;
    int writable;
} H2PcmStatus;

typedef struct {
    void *data;
    size_t size;
    void *allocation;
} H2CodeBuffer;

typedef struct {
    int year, month, day;
    int hour, minute, second, weekday;
} H2DateTime;

enum { H2_OPAQUE = -1 };

/* Available on entry to h2_main and inside its GUI callbacks. */
static inline const H2Gui *h2_gui(void)
{
    return *(const H2Gui *volatile *)0x81c30004u;
}

const H2Files *h2_files(void);
H2Firmware h2_firmware(void);
void *h2_malloc(size_t bytes);
void *h2_calloc(size_t count, size_t element_size);
void *h2_realloc(void *pointer, size_t bytes);
void h2_free(void *pointer);
/* Zero-initialize the buffer before allocating 32-byte-aligned code storage. */
int h2_code_alloc(H2CodeBuffer *buffer, size_t bytes);
/* Synchronize generated or patched code before entering it. Returns 0 on success. */
int h2_code_sync(const H2CodeBuffer *buffer, size_t offset, size_t bytes);
void h2_code_free(H2CodeBuffer *buffer);
/* Reads the device's calendar. Month is 1-12 and Sunday is weekday 0. */
int h2_read_clock(H2DateTime *time);

#define H2_FRAME_CLOCK_HZ 8192u
/* Start and read an elapsed time source for frame pacing. Returns 0 on success. */
int h2_frame_clock_start(void);
int h2_frame_clock_read(uint64_t *ticks);
void h2_frame_clock_stop(void);

/* Client-area touch coordinates from a window callback. Returns 1 for touch messages. */
int h2_decode_touch(uint32_t message, uintptr_t wparam, uintptr_t lparam, H2Touch *touch);
int h2_run_fullscreen(H2WindowProc procedure, uintptr_t init_parameter);
/* Read held scancodes while the native GUI message loop is active. */
int h2_key_down(unsigned scancode);
int h2_read_keys(H2Keys *keys);
int h2_read_pointer(H2Pointer *pointer);

/* Non-blocking input for fullscreen frame loops without a GUI message pump.
 * Pointer coordinates are valid only while H2_POINTER_PRESSED is set. */
int h2_poll_pointer(H2Pointer *pointer);
int h2_poll_keys(H2Keys *keys);
/* Discard accumulated input once when returning to the native GUI. */
void h2_finish_polling(void);

/* The draw framebuffer is shared with the GUI. Use it while your window is active. */
uint16_t *h2_framebuffer(void);
int h2_present_full(void);

static inline uint16_t h2_rgb565(uint8_t red, uint8_t green, uint8_t blue)
{
    return (uint16_t)(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
}

/* Tightly packed RGB565 rows. Regions use x, y, width and height. */
int h2_blit_rgb565(int x, int y, int width, int height, const uint16_t *pixels);
int h2_read_rgb565(int x, int y, int width, int height, uint16_t *pixels);
int h2_present_region(int x, int y, int width, int height);

/* Clipped framebuffer operations. Source stride is in pixels. */
int h2_fill_rect(int x, int y, int width, int height, uint16_t color);
int h2_blit_sprite(int x, int y, int width, int height, const uint16_t *pixels,
                   int stride, int color_key);
/* Applies image alpha, if present, and skips pixels matching the color key. */
int h2_blit_sprite_scaled(int x, int y, int width, int height, const H2Image *image, int color_key);

/* Use the system font. Text is a NUL-terminated GBK string. */
int h2_text_measure(const char *text, H2TextSize *size);
int h2_text_draw(int x, int y, uint16_t color, uint16_t background, const char *text);

/* Auto-detect BMP, JPEG and PNG. Returns 0 on success. Initialize the image to {0}. */
int h2_image_load(const char *path, H2Image *image);
int h2_image_decode(const void *data, size_t size, H2Image *image);
/* BMP-only loaders also return owned RGB565 pixels. Free the image before reusing it. */
int h2_image_load_bmp(const char *path, H2Image *image);
int h2_image_load_bmp_memory(const void *bmp, size_t size, H2Image *image);
void h2_image_free(H2Image *image);

/* Native V3.20 selector on B: or C:. Use GBK and a trailing backslash,
 * e.g. "B:\\GBA\\", "gba;gb;gbc". Returns 1 with a full path, 0 on
 * cancellation or -1 on error. Output must be separate from the inputs. */
int h2_select_file(const char *directory, const char *extensions, const char *title,
                   char *output, size_t capacity);

/* Exact byte counts, with 0 for success and -1 for a short transfer or error. */
int h2_file_read_exact(H2File *file, void *data, size_t bytes);
int h2_file_write_exact(H2File *file, const void *data, size_t bytes);
/* Returns bytes or -1 and restores the current file position on success. */
int h2_file_size(H2File *file);
/* Returns 0 and fills the file size and type, or -1 on error. */
int h2_file_stat(const char *path, H2FileStat *result);
/* Read a whole file into owned memory. Free the blob before reusing it. */
int h2_blob_load(const char *path, H2Blob *blob);
void h2_blob_free(H2Blob *blob);

/* Native media player. Keep the memory WAV valid until its handle is closed. */
H2Audio *h2_audio_open_file(const char *path);
H2Audio *h2_audio_open_wav(const void *wav, size_t size);
/* Play once. Play and stop return 1 when the player accepts the request. */
int h2_audio_play(H2Audio *audio);
/* The count includes the first play. Zero loops until stopped. */
int h2_audio_play_times(H2Audio *audio, unsigned count);
/* Play a segment. End zero means to the end of the sound. */
int h2_audio_play_range(H2Audio *audio, unsigned start_ms, unsigned end_ms, unsigned count);
/* Pause and resume the current sound in the shared native player. */
int h2_audio_pause(void);
int h2_audio_resume(void);
/* Seek in the current sound. The position is in milliseconds from its start. */
int h2_audio_seek(unsigned position_ms);
int h2_audio_stop(H2Audio *audio);
/* Returns 1 when playback information is available for this handle. */
int h2_audio_get_info(H2Audio *audio, H2AudioInfo *info);
void h2_audio_close(H2Audio *audio);

/* One playback stream with signed, interleaved 16-bit mono or stereo PCM. */
H2Pcm *h2_pcm_open(unsigned sample_rate_hz, unsigned channels);
/* Copies complete 16-byte groups into the driver. Retry the remaining frames later. */
size_t h2_pcm_write(H2Pcm *stream, const int16_t *samples, size_t frames);
/* Playback position is measured at the DMA boundary. Returns 0 on success. */
int h2_pcm_get_status(H2Pcm *stream, H2PcmStatus *status);
/* Drops queued sound and resets the frame counters. */
int h2_pcm_discard(H2Pcm *stream);
int h2_pcm_close(H2Pcm *stream);

static inline int h2_message_box(H2Window parent, const char *text, const char *title,
                                 unsigned flags)
{
    return h2_gui()->message_box(parent, text, title, flags);
}

static inline unsigned h2_command_id(uintptr_t wparam)
{
    return wparam & 0xffffu;
}

int h2_main(void);

#endif
