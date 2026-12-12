#include "h2_sdk.h"
#include "h2_string.h"

typedef struct {
    int x, y, width, height;
    int left_skip, top_skip;
} Clip;

static int clip_screen(Clip *clip, int x, int y, int width, int height)
{
    if (x >= H2_SCREEN_WIDTH || y >= H2_SCREEN_HEIGHT || x <= -width || y <= -height)
        return 0;

    clip->left_skip = x < 0 ? -x : 0;
    clip->top_skip = y < 0 ? -y : 0;
    clip->x = x + clip->left_skip;
    clip->y = y + clip->top_skip;
    clip->width = width - clip->left_skip;
    clip->height = height - clip->top_skip;
    if (clip->width > H2_SCREEN_WIDTH - clip->x)
        clip->width = H2_SCREEN_WIDTH - clip->x;
    if (clip->height > H2_SCREEN_HEIGHT - clip->y)
        clip->height = H2_SCREEN_HEIGHT - clip->y;
    return 1;
}

int h2_fill_rect(int x, int y, int width, int height, uint16_t color)
{
    if (width <= 0 || height <= 0)
        return -1;
    Clip clip;
    if (!clip_screen(&clip, x, y, width, height))
        return 0;

    uint16_t *first = h2_framebuffer() + clip.y * H2_FRAMEBUFFER_STRIDE + clip.x;
    for (int y_row = 0; y_row < clip.height; ++y_row) {
        uint16_t *row = first + y_row * H2_FRAMEBUFFER_STRIDE;
        for (int x_column = 0; x_column < clip.width; ++x_column)
            row[x_column] = color;
    }
    return 0;
}

int h2_blit_sprite(int x, int y, int width, int height, const uint16_t *pixels,
                   int stride, int color_key)
{
    if (!pixels || width <= 0 || height <= 0 || stride < width ||
        (size_t)stride > SIZE_MAX / sizeof(*pixels) / (size_t)height ||
        color_key < H2_OPAQUE || color_key > UINT16_MAX)
        return -1;
    Clip clip;
    if (!clip_screen(&clip, x, y, width, height))
        return 0;

    const uint16_t *source = pixels + (size_t)clip.top_skip * stride + clip.left_skip;
    uint16_t *first = h2_framebuffer() + clip.y * H2_FRAMEBUFFER_STRIDE + clip.x;
    for (int y_row = 0; y_row < clip.height; ++y_row) {
        uint16_t *row = first + y_row * H2_FRAMEBUFFER_STRIDE;
        const uint16_t *from = source + (size_t)y_row * stride;
        if (color_key == H2_OPAQUE) {
            memcpy(row, from, clip.width * sizeof(*row));
        } else {
            for (int x_column = 0; x_column < clip.width; ++x_column) {
                if (from[x_column] != color_key)
                    row[x_column] = from[x_column];
            }
        }
    }
    return 0;
}

static uint16_t blend_rgb565(uint16_t foreground, uint16_t background, unsigned alpha)
{
    unsigned inverse = 255 - alpha;
    unsigned red = ((foreground >> 11) * alpha + (background >> 11) * inverse + 127) / 255;
    unsigned green = (((foreground >> 5) & 63) * alpha + ((background >> 5) & 63) * inverse + 127) / 255;
    unsigned blue = ((foreground & 31) * alpha + (background & 31) * inverse + 127) / 255;
    return (uint16_t)((red << 11) | (green << 5) | blue);
}

int h2_blit_sprite_scaled(int x, int y, int width, int height, const H2Image *image, int color_key)
{
    if (!image || !image->pixels || image->width <= 0 || image->height <= 0 ||
        width <= 0 || height <= 0 || color_key < H2_OPAQUE || color_key > UINT16_MAX ||
        (size_t)image->width > SIZE_MAX / sizeof(uint16_t) / (size_t)image->height)
        return -1;
    if (!image->alpha && width == image->width && height == image->height)
        return h2_blit_sprite(x, y, width, height, image->pixels, width, color_key);

    Clip clip;
    if (!clip_screen(&clip, x, y, width, height))
        return 0;

    unsigned source_width = image->width, source_height = image->height;
    unsigned dest_width = width, dest_height = height;
    unsigned step_x = source_width / dest_width, rest_x = source_width % dest_width;
    unsigned step_y = source_height / dest_height, rest_y = source_height % dest_height;
    uint64_t left = (uint64_t)clip.left_skip * source_width;
    uint64_t top = (uint64_t)clip.top_skip * source_height;
    unsigned first_x = (unsigned)(left / dest_width), first_error_x = (unsigned)(left % dest_width);
    unsigned source_y = (unsigned)(top / dest_height), error_y = (unsigned)(top % dest_height);

    uint16_t *first = h2_framebuffer() + clip.y * H2_FRAMEBUFFER_STRIDE + clip.x;
    for (int row = 0; row < clip.height; ++row) {
        uint16_t *dest = first + row * H2_FRAMEBUFFER_STRIDE;
        size_t offset = (size_t)source_y * source_width;
        const uint16_t *source = image->pixels + offset;
        const uint8_t *opacity = image->alpha ? image->alpha + offset : NULL;
        unsigned source_x = first_x, error_x = first_error_x;
        for (int column = 0; column < clip.width; ++column) {
            uint16_t color = source[source_x];
            unsigned alpha = opacity ? opacity[source_x] : 255;
            if (alpha && color != color_key)
                dest[column] = alpha == 255 ? color : blend_rgb565(color, dest[column], alpha);
            source_x += step_x;
            error_x += rest_x;
            if (error_x >= dest_width) {
                ++source_x;
                error_x -= dest_width;
            }
        }
        source_y += step_y;
        error_y += rest_y;
        if (error_y >= dest_height) {
            ++source_y;
            error_y -= dest_height;
        }
    }
    return 0;
}

int h2_text_measure(const char *text, H2TextSize *size)
{
    if (!text || !size)
        return -1;
    return h2_gui()->text_extent(H2_SCREEN_DC, text, -1, size);
}

int h2_text_draw(int x, int y, uint16_t color, uint16_t background, const char *text)
{
    if (!text || x < 0 || x >= H2_SCREEN_WIDTH || y < 0 || y >= H2_SCREEN_HEIGHT)
        return -1;
    const H2Gui *gui = h2_gui();
    uint32_t original_color = gui->set_text_color(H2_SCREEN_DC, color);
    uint32_t original_background = gui->set_background_color(H2_SCREEN_DC, background);
    int width = gui->text_out(H2_SCREEN_DC, x, y, text, -1);
    gui->set_background_color(H2_SCREEN_DC, original_background);
    gui->set_text_color(H2_SCREEN_DC, original_color);
    return width;
}

typedef struct {
    H2File *file;
    const uint8_t *bytes;
    size_t size, position;
} BmpInput;

static int bmp_read(BmpInput *input, void *output, size_t bytes)
{
    if (bytes > input->size - input->position)
        return -1;
    if (input->file) {
        if (h2_file_read_exact(input->file, output, bytes))
            return -1;
    } else {
        memcpy(output, input->bytes + input->position, bytes);
    }
    input->position += bytes;
    return 0;
}

static uint16_t read_u16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | (uint16_t)bytes[1] << 8);
}

static uint32_t read_u32(const uint8_t *bytes)
{
    return read_u16(bytes) | (uint32_t)read_u16(bytes + 2) << 16;
}

/* Read a Windows BITMAPINFOHEADER or later DIB header. Rows are aligned to four bytes. */
static int load_bmp(BmpInput *input, H2Image *image)
{
    enum { BMP_RGB = 0, BMP_BITFIELDS = 3 };
    uint8_t header[54];
    if (bmp_read(input, header, sizeof(header)) ||
        header[0] != 'B' || header[1] != 'M' || read_u16(header + 26) != 1)
        return -1;

    uint32_t dib_size = read_u32(header + 14);
    uint32_t offset = read_u32(header + 10);
    int32_t width = (int32_t)read_u32(header + 18);
    int32_t signed_height = (int32_t)read_u32(header + 22);
    unsigned bits = read_u16(header + 28);
    uint32_t compression = read_u32(header + 30);
    if (dib_size < 40 || dib_size > input->size - 14 || offset < 14 + dib_size ||
        offset > input->size || width <= 0 || signed_height == 0 || signed_height == INT32_MIN)
        return -1;
    if ((bits != 16 && bits != 24) ||
        (compression != BMP_RGB && !(bits == 16 && compression == BMP_BITFIELDS)))
        return -1;

    int rgb565 = compression == BMP_BITFIELDS;
    if (rgb565) {
        uint8_t masks[12];
        if ((dib_size != 40 && dib_size < 52) || offset < sizeof(header) + sizeof(masks) ||
            bmp_read(input, masks, sizeof(masks)) || read_u32(masks) != 0xf800 ||
            read_u32(masks + 4) != 0x07e0 || read_u32(masks + 8) != 0x001f)
            return -1;
    }

    int height = signed_height < 0 ? -signed_height : signed_height;
    uint64_t row_bytes = ((uint64_t)width * (bits / 8) + 3) & ~UINT64_C(3);
    uint64_t pixel_bytes = (uint64_t)width * height * sizeof(uint16_t);
    if (row_bytes * height > input->size - offset || pixel_bytes > SIZE_MAX ||
        (input->file && h2_files()->seek(input->file, (int)offset, H2_SEEK_SET) < 0))
        return -1;

    uint16_t *pixels = h2_malloc((size_t)pixel_bytes);
    uint8_t *buffer = pixels && input->file ? h2_malloc((size_t)row_bytes) : NULL;
    if (!pixels || (input->file && !buffer)) {
        h2_free(pixels);
        return -1;
    }
    input->position = offset;
    int status = 0;
    for (int row = 0; row < height; ++row) {
        const uint8_t *scanline = buffer;
        if (!buffer) {
            scanline = input->bytes + input->position;
            input->position += (size_t)row_bytes;
        } else if (bmp_read(input, buffer, (size_t)row_bytes)) {
            status = -1;
            break;
        }
        int y = signed_height < 0 ? row : height - row - 1;
        uint16_t *dest = pixels + (size_t)y * width;
        if (rgb565) {
            memcpy(dest, scanline, (size_t)width * sizeof(*dest));
        } else if (bits == 24) {
            for (int x = 0; x < width; ++x) {
                const uint8_t *bgr = scanline + (size_t)x * 3;
                dest[x] = h2_rgb565(bgr[2], bgr[1], bgr[0]);
            }
        } else {
            for (int x = 0; x < width; ++x) {
                uint16_t rgb555 = read_u16(scanline + (size_t)x * 2);
                dest[x] = (uint16_t)(((rgb555 & 0x7fe0u) << 1) |
                                     ((rgb555 & 0x0200u) >> 4) | (rgb555 & 0x001fu));
            }
        }
    }
    h2_free(buffer);
    if (status) {
        h2_free(pixels);
        return status;
    }
    *image = (H2Image){ .width = width, .height = height, .pixels = pixels };
    return 0;
}

int h2_image_load_bmp(const char *path, H2Image *image)
{
    if (!path || !image)
        return -1;
    const H2Files *fs = h2_files();
    H2File *file = fs->open(path, "rb");
    if (!file)
        return -1;
    int size = h2_file_size(file);
    BmpInput input = { .file = file, .size = size < 0 ? 0 : (size_t)size };
    H2Image loaded = {0};
    int status = load_bmp(&input, &loaded);
    if (fs->close(file) < 0 || status) {
        h2_image_free(&loaded);
        return -1;
    }
    *image = loaded;
    return 0;
}

int h2_image_load_bmp_memory(const void *bmp, size_t size, H2Image *image)
{
    if (!bmp || !image)
        return -1;
    BmpInput input = { .bytes = bmp, .size = size };
    return load_bmp(&input, image);
}

void h2_image_free(H2Image *image)
{
    if (image) {
        h2_free(image->alpha);
        h2_free(image->pixels);
        *image = (H2Image){0};
    }
}
