#include "h2_sdk.h"
#include "h2_string.h"

enum { TRANSFER_CHUNK = 64 * 1024 };

typedef struct {
    uint16_t drive, mode, source_drive, reserved;
    uint32_t size, times[3];
} NativeFileStat;

typedef int (*StatFile)(const char *, NativeFileStat *);

_Static_assert(sizeof(NativeFileStat) == 0x18, "H2 stat ABI");

/* The V3.20 ebook reader and drawing app pass this record to GUI+0x674.
 * Both lists belong to the caller, including on cancellation. The node
 * layout beyond the file name is private to the system. */
typedef struct { const char *name; } FileEntry;
typedef struct {
    char *start;
    const char *extensions;
    char *directory;
    const char *title;
    void *files, *selection;
    int count, index, cursor, page;
    uint32_t reserved28[2];
    int mode, first, last;
    uint32_t reserved3c[12];
} FileDialog;
_Static_assert(offsetof(FileDialog, count) == 0x18 && offsetof(FileDialog, mode) == 0x30 &&
               sizeof(FileDialog) == 0x6c, "H2 native file dialog ABI");

typedef void (*ShowFiles)(FileDialog *);
typedef const FileEntry *(*GetEntry)(void *, int);
typedef void (*FreeList)(void *);

int h2_select_file(const char *directory, const char *extensions, const char *title,
                   char *output, size_t capacity)
{
    if (!output || !capacity)
        return -1;
    output[0] = 0;
    if (!directory || !extensions || !*extensions || !title)
        return -1;
    size_t n = strlen(directory);
    if (n < 3 || n > 256 || (directory[0] != 'B' && directory[0] != 'C' &&
        directory[0] != 'b' && directory[0] != 'c') || directory[1] != ':' ||
        directory[2] != '\\' || directory[n - 1] != '\\')
        return -1;

    ShowFiles show = (ShowFiles)h2_service_entry(H2_SERVICE_GUI, 0x674);
    GetEntry get = (GetEntry)h2_service_entry(H2_SERVICE_GUI, 0x66c);
    FreeList release = (FreeList)h2_service_entry(H2_SERVICE_GUI, 0x670);
    if (!show || !get || !release)
        return -1;

    /* Firmware writes back the directory even when it falls back to B:\. */
    char path[520] = {0};
    memcpy(path, directory, n + 1);
    FileDialog dialog = {
        .start = path, .directory = path, .extensions = extensions, .title = title,
        .index = -1, .cursor = -1, .page = -1, .mode = 0, .first = -1, .last = -1
    };
    show(&dialog);
    int result = 0;
    if (dialog.count > 0) {
        result = -1;
        if (dialog.files && dialog.index >= 0 && dialog.index < dialog.count) {
            const FileEntry *item = get(dialog.files, dialog.index);
            path[sizeof(path) - 1] = 0;
            size_t prefix = strlen(path);
            if (item && item->name && *item->name) {
                /* Search results can contain an absolute path instead of a basename. */
                size_t length = strlen(item->name);
                int absolute = length >= 3 && item->name[1] == ':' && item->name[2] == '\\';
                if (absolute)
                    prefix = 0;
                if ((absolute || (prefix && path[prefix - 1] == '\\')) &&
                    prefix < capacity && length < capacity - prefix) {
                    memcpy(output, path, prefix);
                    memcpy(output + prefix, item->name, length + 1);
                    result = 1;
                }
            }
        }
    }
    if (dialog.files)
        release(dialog.files);
    if (dialog.selection && dialog.selection != dialog.files)
        release(dialog.selection);
    return result;
}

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
