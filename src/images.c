#include "h2_sdk.h"
#include "h2_string.h"

typedef struct {
    uint32_t type, width, height, pitch, format;
    void *surface;
    uint32_t color_key;
} NativeBitmap;

typedef struct {
    const uint8_t *data;
    uint32_t length;
} JpegSource;

typedef struct {
    uint32_t magic, layout, width, height, depth, pixel_offset, pixel_bytes, reserved;
} PngSurface;

typedef int (*JpegDecoder)(H2DC, NativeBitmap *, JpegSource *);
typedef int (*PngDecoder)(H2DC, NativeBitmap *, const void *, uint32_t);

_Static_assert(sizeof(NativeBitmap) == 0x1c && offsetof(NativeBitmap, surface) == 0x14,
               "H2 bitmap ABI");
_Static_assert(sizeof(JpegSource) == 8 && sizeof(PngSurface) == 0x20, "H2 image decoder ABI");

static uint32_t read_be32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 |
           (uint32_t)bytes[2] << 8 | bytes[3];
}

static int jpeg_size(const uint8_t *data, size_t size, uint32_t *width, uint32_t *height)
{
    size_t offset = 2;
    while (offset < size && data[offset++] == 0xff) {
        while (offset < size && data[offset] == 0xff)
            ++offset;
        if (size - offset < 3)
            break;
        unsigned marker = data[offset++];
        size_t length = (size_t)data[offset] << 8 | data[offset + 1];
        if (marker == 0xda || marker == 0xd9 || length < 2 || length > size - offset)
            break;
        if (marker == 0xc0 || marker == 0xc2) {
            if (length < 8 || data[offset + 2] != 8 ||
                (data[offset + 7] != 1 && data[offset + 7] != 3))
                break;
            *height = (uint32_t)data[offset + 3] << 8 | data[offset + 4];
            *width = (uint32_t)data[offset + 5] << 8 | data[offset + 6];
            /* The firmware switches to scaled output above this size. */
            return *width && *height && *width * *height <= 0x177000;
        }
        offset += length;
    }
    return 0;
}

static int decode_jpeg(const uint8_t *data, size_t size, H2Image *image)
{
    uint32_t width, height;
    if (size > INT32_MAX - 2u || !jpeg_size(data, size, &width, &height))
        return -1;

    uint8_t *padded = h2_malloc(size + 2);
    if (!padded)
        return -1;
    memcpy(padded, data, size);
    /* The firmware extends the length in place by one byte. */
    padded[size] = padded[size + 1] = 0;
    JpegSource source = { .data = padded, .length = size };
    NativeBitmap bitmap = {0};
    const JpegDecoder *slot = (const JpegDecoder *)((uintptr_t)h2_gui() + 0xa40u);
    int status = (*slot)(H2_SCREEN_DC, &bitmap, &source);
    h2_free(padded);

    if (status || !bitmap.surface || width != bitmap.width || height != bitmap.height) {
        h2_free(bitmap.surface);
        return -1;
    }
    *image = (H2Image){ .width = width, .height = height, .pixels = bitmap.surface };
    return 0;
}

static PngDecoder png_decoder(void)
{
    /* PNG is an OS2 entry point in the two supported firmware images. */
    uintptr_t address = h2_firmware() == H2_V320_NAND ? 0x80493e10u : 0x80482de0u;
    const volatile uint32_t *entry = (const volatile uint32_t *)address;
    if (entry[0] != 0x27bdff98 || entry[1] != 0xafb3004c ||
        entry[2] != 0xafb20048 || entry[3] != 0xafb10044)
        return NULL;
    return (PngDecoder)address;
}

static int decode_png(const uint8_t *data, size_t size, H2Image *image)
{
    if (size < 33 || size > INT32_MAX || read_be32(data + 8) != 13 ||
        memcmp(data + 12, "IHDR", 4) || data[24] != 8 ||
        (data[25] != 2 && data[25] != 6) || data[26] || data[27] || data[28])
        return -1;

    uint32_t width = read_be32(data + 16), height = read_be32(data + 20);
    unsigned bytes_per_pixel = data[25] == 6 ? 3 : 2;
    uint64_t wide_stride = ((uint64_t)width * bytes_per_pixel + 3) & ~UINT64_C(3);
    if (!width || !height || wide_stride > (32u * 1024u * 1024u - sizeof(PngSurface)) / height)
        return -1;
    size_t stride = (size_t)wide_stride;
    size_t count = (size_t)width * height;
    int has_alpha = bytes_per_pixel == 3;

    PngDecoder decoder = png_decoder();
    if (!decoder)
        return -1;
    NativeBitmap bitmap = {0};
    int status = decoder(H2_SCREEN_DC, &bitmap, data, size);
    const PngSurface *surface = bitmap.surface;
    if (status || !surface || bitmap.width != width || bitmap.height != height ||
        surface->magic != 0x595a5956u || surface->layout != (has_alpha ? 3u : 1u) ||
        surface->width != width || surface->height != height || surface->depth != 8 * bytes_per_pixel ||
        surface->pixel_offset != sizeof(*surface) || surface->pixel_bytes != stride * height) {
        h2_free(bitmap.surface);
        return -1;
    }

    H2Image decoded = { .width = width, .height = height, .pixels = h2_malloc(count * sizeof(uint16_t)) };
    if (has_alpha && decoded.pixels)
        decoded.alpha = h2_malloc(count);
    if (!decoded.pixels || (has_alpha && !decoded.alpha)) {
        h2_image_free(&decoded);
        h2_free(bitmap.surface);
        return -1;
    }

    const uint8_t *rows = (const uint8_t *)(surface + 1);
    for (size_t y = 0; y < height; ++y) {
        const uint8_t *row = rows + y * stride;
        uint16_t *pixels = decoded.pixels + y * width;
        if (has_alpha) {
            uint8_t *alpha = decoded.alpha + y * width;
            for (size_t x = 0; x < width; ++x) {
                pixels[x] = (uint16_t)(row[0] | (uint16_t)row[1] << 8);
                alpha[x] = row[2];
                row += 3;
            }
        } else {
            memcpy(pixels, row, width * sizeof(*pixels));
        }
    }
    h2_free(bitmap.surface);
    *image = decoded;
    return 0;
}

int h2_image_decode(const void *data, size_t size, H2Image *image)
{
    static const uint8_t png_signature[] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
    const uint8_t *bytes = data;
    if (!data || !image || size < 2)
        return -1;
    if (bytes[0] == 'B' && bytes[1] == 'M')
        return h2_image_load_bmp_memory(data, size, image);
    if (bytes[0] == 0xff && bytes[1] == 0xd8)
        return decode_jpeg(bytes, size, image);
    if (size >= sizeof(png_signature) && !memcmp(data, png_signature, sizeof(png_signature)))
        return decode_png(bytes, size, image);
    return -1;
}

int h2_image_load(const char *path, H2Image *image)
{
    H2Blob blob = {0};
    if (!image || h2_blob_load(path, &blob))
        return -1;
    int status = h2_image_decode(blob.data, blob.size, image);
    h2_blob_free(&blob);
    return status;
}
