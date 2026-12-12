#include "h2_sdk.h"

enum { TRANSFER_CHUNK = 64 * 1024 };

typedef struct {
    uint16_t drive, mode, source_drive, reserved;
    uint32_t size, times[3];
} NativeFileStat;

typedef int (*StatFile)(const char *, NativeFileStat *);

_Static_assert(sizeof(NativeFileStat) == 0x18, "H2 stat ABI");

int h2_file_read_exact(H2File *file, void *data, size_t bytes)
{
    if (!file || (!data && bytes))
        return -1;

    unsigned char *out = data;
    const H2Files *fs = h2_files();
    while (bytes) {
        size_t requested = bytes < TRANSFER_CHUNK ? bytes : TRANSFER_CHUNK;
        size_t received = fs->read(out, 1, requested, file);
        if (!received || received > requested)
            return -1;
        out += received;
        bytes -= received;
    }
    return 0;
}

int h2_file_write_exact(H2File *file, const void *data, size_t bytes)
{
    if (!file || (!data && bytes))
        return -1;

    const unsigned char *in = data;
    const H2Files *fs = h2_files();
    while (bytes) {
        size_t requested = bytes < TRANSFER_CHUNK ? bytes : TRANSFER_CHUNK;
        size_t written = fs->write(in, 1, requested, file);
        if (!written || written > requested)
            return -1;
        in += written;
        bytes -= written;
    }
    return 0;
}

int h2_file_size(H2File *file)
{
    if (!file)
        return -1;
    const H2Files *fs = h2_files();
    int origin = fs->tell(file);
    if (origin < 0)
        return -1;
    int size = fs->seek(file, 0, H2_SEEK_END) < 0 ? -1 : fs->tell(file);
    return fs->seek(file, origin, H2_SEEK_SET) < 0 ? -1 : size;
}

int h2_file_stat(const char *path, H2FileStat *result)
{
    if (!path || !result)
        return -1;
    StatFile stat_file = (StatFile)h2_service_entry(H2_SERVICE_FILES, 0x54);
    NativeFileStat native = {0};
    if (!stat_file || stat_file(path, &native))
        return -1;
    *result = (H2FileStat){ .size = native.size, .is_directory = (native.mode & 0x4000) != 0 };
    return 0;
}

int h2_blob_load(const char *path, H2Blob *blob)
{
    if (!path || !blob)
        return -1;
    const H2Files *fs = h2_files();
    H2File *file = fs->open(path, "rb");
    if (!file)
        return -1;

    int size = h2_file_size(file);
    void *data = size < 0 ? NULL : h2_malloc(size ? (size_t)size : 1);
    int status = data ? h2_file_read_exact(file, data, (size_t)size) : -1;
    if (fs->close(file) < 0 || status) {
        h2_free(data);
        return -1;
    }
    *blob = (H2Blob){ .data = data, .size = (size_t)size };
    return 0;
}

void h2_blob_free(H2Blob *blob)
{
    if (blob) {
        h2_free(blob->data);
        *blob = (H2Blob){0};
    }
}
