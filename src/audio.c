#include "h2_sdk.h"
#include "h2_string.h"

typedef struct {
    int format, source;
    const char *path;
    uint32_t reserved[5];
    const void *data;
    size_t size;
} MediaSource;

typedef struct {
    int start_ms, end_ms, plays;
} MediaPlayback;

typedef struct {
    uint32_t available, state;
    uint32_t duration_ms, position_ms;
    uint32_t bit_rate, sample_rate_hz;
} MediaInfo;

typedef struct {
    unsigned channels, sample_rate_hz, sample_bits;
    uint32_t reserved[2];
} PcmFormat;

typedef struct {
    H2Audio *(*open)(MediaSource *);
    int (*close)(H2Audio *);
    uint8_t reserved_08[4];
    int (*seek)(H2Audio *, int position_ms, int origin);
    int (*play)(H2Audio *, const MediaPlayback *);
    uint8_t reserved_14[4];
    int (*pause)(void);
    int (*resume)(void);
    int (*stop)(H2Audio *);
    uint8_t reserved_24[8];
    int (*get_info)(H2Audio *, MediaInfo *);
    uint8_t reserved_30[0xe8 - 0x30];
    int (*pcm_open)(void **, PcmFormat *);
    int (*pcm_close)(void *);
    uint8_t reserved_f0[8];
    int (*pcm_position)(void *, uint32_t *bytes);
    uint8_t reserved_fc[4];
    int (*pcm_writable)(void *);
    int (*pcm_discard)(void *);
    uint8_t reserved_108[8];
    size_t (*pcm_write)(void *, const int16_t *, size_t bytes);
} Media;

_Static_assert(sizeof(MediaSource) == 0x28, "H2 media source ABI");
_Static_assert(offsetof(MediaSource, data) == 0x20, "H2 memory source offset");
_Static_assert(offsetof(Media, play) == 0x10 && offsetof(Media, stop) == 0x20, "H2 media slots");
_Static_assert(offsetof(Media, seek) == 0x0c, "H2 media seek slot");
_Static_assert(offsetof(Media, pause) == 0x18 && offsetof(Media, resume) == 0x1c, "H2 media pause slots");
_Static_assert(offsetof(Media, get_info) == 0x2c && sizeof(MediaInfo) == 0x18, "H2 media info ABI");
_Static_assert(sizeof(PcmFormat) == 20, "H2 PCM format ABI");
_Static_assert(offsetof(Media, pcm_open) == 0xe8 && offsetof(Media, pcm_close) == 0xec, "H2 PCM lifetime slots");
_Static_assert(offsetof(Media, pcm_position) == 0xf8, "H2 PCM position slot");
_Static_assert(offsetof(Media, pcm_writable) == 0x100 && offsetof(Media, pcm_discard) == 0x104,
               "H2 PCM queue slots");
_Static_assert(offsetof(Media, pcm_write) == 0x110, "H2 PCM write slot");

struct H2Pcm {
    void *driver;
    unsigned frame_bytes;
    uint64_t written_bytes, played_bytes;
};

enum { PCM_DMA_GROUP = 16, PCM_BUFFER_BYTES = 0xc000, PCM_BUFFER_COUNT = 4 };
static H2Pcm pcm;

static const Media *media(void)
{
    return *(const Media *volatile *)0x81c3000cu;
}

H2Audio *h2_audio_open_file(const char *path)
{
    if (!path || !*path)
        return NULL;
    MediaSource source = { .format = -1, .source = 1, .path = path };
    return media()->open(&source);
}

H2Audio *h2_audio_open_wav(const void *wav, size_t size)
{
    const uint8_t *header = wav;
    if (!wav || size < 12 || size > INT32_MAX || memcmp(header, "RIFF", 4) || memcmp(header + 8, "WAVE", 4))
        return NULL;
    MediaSource source = { .format = 4, .source = 0x80, .data = wav, .size = size };
    return media()->open(&source);
}

int h2_audio_play(H2Audio *audio)
{
    return h2_audio_play_times(audio, 1);
}

int h2_audio_play_times(H2Audio *audio, unsigned count)
{
    return h2_audio_play_range(audio, 0, 0, count);
}

int h2_audio_play_range(H2Audio *audio, unsigned start_ms, unsigned end_ms, unsigned count)
{
    if (!audio || pcm.driver || start_ms > INT32_MAX || end_ms > INT32_MAX || count > INT32_MAX ||
        (end_ms && end_ms <= start_ms))
        return 0;
    const MediaPlayback playback = { .start_ms = start_ms, .end_ms = end_ms, .plays = count };
    return media()->play(audio, &playback) != 0;
}

int h2_audio_pause(void)
{
    return !pcm.driver && media()->pause() != 0;
}

int h2_audio_resume(void)
{
    return !pcm.driver && media()->resume() != 0;
}

int h2_audio_seek(unsigned position_ms)
{
    MediaInfo current = {0};
    const Media *player = media();
    if (pcm.driver || position_ms > INT32_MAX || !player->get_info(NULL, &current) ||
        !current.available || (current.state != 2 && current.state != 3))
        return 0;
    return player->seek(NULL, (int)position_ms, H2_SEEK_SET) != 0;
}

int h2_audio_stop(H2Audio *audio)
{
    return audio && !pcm.driver && media()->stop(audio) != 0;
}

int h2_audio_get_info(H2Audio *audio, H2AudioInfo *info)
{
    MediaInfo native = {0};
    if (!audio || !info || !media()->get_info(audio, &native) || !native.available)
        return 0;
    *info = (H2AudioInfo){
        .duration_ms = native.duration_ms,
        .position_ms = native.position_ms,
        .sample_rate_hz = native.sample_rate_hz,
        .bit_rate = native.bit_rate,
        .playing = native.state == 2,
    };
    return 1;
}

void h2_audio_close(H2Audio *audio)
{
    if (audio)
        media()->close(audio);
}

H2Pcm *h2_pcm_open(unsigned sample_rate_hz, unsigned channels)
{
    if (pcm.driver || (channels != 1 && channels != 2))
        return NULL;
    switch (sample_rate_hz) {
    case 8000: case 11025: case 12000: case 16000: case 22050:
    case 24000: case 32000: case 44100: case 48000:
        break;
    default:
        return NULL;
    }

    const Media *player = media();
    MediaInfo current = {0};
    if (player->get_info(NULL, &current) && current.available &&
        (current.state == 2 || current.state == 3))
        return NULL;

    PcmFormat format = { .channels = channels, .sample_rate_hz = sample_rate_hz, .sample_bits = 16 };
    void *driver = NULL;
    if (player->pcm_open(&driver, &format) || !driver)
        return NULL;
    pcm = (H2Pcm){ .driver = driver, .frame_bytes = channels * sizeof(int16_t) };
    return &pcm;
}

size_t h2_pcm_write(H2Pcm *stream, const int16_t *samples, size_t frames)
{
    if (stream != &pcm || !pcm.driver || !samples || (uintptr_t)samples % _Alignof(int16_t))
        return 0;

    size_t maximum = PCM_BUFFER_BYTES / pcm.frame_bytes;
    size_t bytes = (frames < maximum ? frames : maximum) * pcm.frame_bytes;
    bytes &= ~(size_t)(PCM_DMA_GROUP - 1u);
    const Media *player = media();
    if (!bytes || !player->pcm_writable(pcm.driver))
        return 0;

    size_t written = player->pcm_write(pcm.driver, samples, bytes);
    if (written > bytes || written % pcm.frame_bytes)
        return 0;
    pcm.written_bytes += written;
    return written / pcm.frame_bytes;
}

int h2_pcm_get_status(H2Pcm *stream, H2PcmStatus *status)
{
    if (stream != &pcm || !pcm.driver || !status)
        return -1;

    const Media *player = media();
    uint32_t position;
    if (player->pcm_position(pcm.driver, &position))
        return -1;
    /* The driver's cumulative byte counter is 32-bit. Outstanding DMA is bounded. */
    uint32_t queued = (uint32_t)pcm.written_bytes - position;
    if (queued <= PCM_BUFFER_BYTES * PCM_BUFFER_COUNT && queued <= pcm.written_bytes) {
        uint64_t played = pcm.written_bytes - queued;
        if (played > pcm.played_bytes)
            pcm.played_bytes = played;
    }
    *status = (H2PcmStatus){
        .written_frames = pcm.written_bytes / pcm.frame_bytes,
        .played_frames = pcm.played_bytes / pcm.frame_bytes,
        .queued_frames = (pcm.written_bytes - pcm.played_bytes) / pcm.frame_bytes,
        .writable = player->pcm_writable(pcm.driver) != 0,
    };
    return 0;
}

int h2_pcm_discard(H2Pcm *stream)
{
    if (stream != &pcm || !pcm.driver || media()->pcm_discard(pcm.driver))
        return -1;
    pcm.written_bytes = 0;
    pcm.played_bytes = 0;
    return 0;
}

int h2_pcm_close(H2Pcm *stream)
{
    if (stream != &pcm || !pcm.driver || media()->pcm_close(pcm.driver))
        return -1;
    pcm = (H2Pcm){0};
    return 0;
}
