#include "h2_sdk.h"

enum {
    COUNTER_ENABLE = 0x10, COUNTER_START = 0x14, COUNTER_STOP = 0x18,
    CLOCK_STOPPED = 0x1c, FLAGS = 0x20, FLAGS_CLEAR = 0x28,
    CLOCK_STOP = 0x2c, IRQ_MASK = 0x30, IRQ_MASK_SET = 0x34, IRQ_MASK_CLEAR = 0x38,
    CLOCK_START = 0x3c,
    FULL = 0x90, HALF = 0x94, COUNTER = 0x98, CONTROL = 0x9c,
    CHANNEL_BIT = 1u << 5, CHANNEL_FLAGS = CHANNEL_BIT | (CHANNEL_BIT << 16),
    PWM_ENABLE = 0x80, CLOCK_OFF = 0x200, CLOCK_PCLK = 0x201, CLOCK_RTC_DIV4 = 0x20a,
    COUNTER_PERIOD = 65536,
};

#define TCU8(offset) (*(volatile uint8_t *)(0xb0002000u + (offset)))
#define TCU16(offset) (*(volatile uint16_t *)(0xb0002000u + (offset)))
#define TCU32(offset) (*(volatile uint32_t *)(0xb0002000u + (offset)))

static const volatile uint32_t *const clock_gate = (const volatile uint32_t *)0xb0000020u;
static const volatile uint32_t *const rtc_seconds = (const volatile uint32_t *)0xb0003004u;

static struct {
    uint16_t full, half, counter, control;
    uint32_t mask, previous_second;
    uint16_t previous_count;
    uint64_t ticks;
    int active, originally_stopped;
} frame_clock;

static int read_sample(uint32_t *second, uint16_t *count)
{
    for (unsigned attempt = 0; attempt < 8; ++attempt) {
        uint32_t before = *rtc_seconds;
        uint16_t a = TCU16(COUNTER);
        uint16_t b = TCU16(COUNTER);
        if (before == *rtc_seconds && (uint16_t)(b - a) <= 1) {
            *second = before;
            *count = b;
            return 0;
        }
    }
    return -1;
}

static int clock_running(void)
{
    return !(*clock_gate & 2u) && (TCU8(COUNTER_ENABLE) & CHANNEL_BIT) &&
           !(TCU32(CLOCK_STOPPED) & CHANNEL_BIT) && TCU16(CONTROL) == CLOCK_RTC_DIV4;
}

static void write_timer(uint16_t full, uint16_t half, uint16_t count, uint16_t control)
{
    /* Period changes require no input clock. Count writes require PCLK / 1. */
    TCU16(CONTROL) = CLOCK_OFF;
    TCU16(FULL) = full;
    TCU16(HALF) = half;
    TCU16(CONTROL) = CLOCK_PCLK;
    TCU16(COUNTER) = count;
    (void)TCU16(COUNTER);
    TCU16(CONTROL) = CLOCK_OFF;
    TCU16(CONTROL) = control;
}

int h2_frame_clock_start(void)
{
    if (frame_clock.active || (*clock_gate & 2u) ||
        (TCU8(COUNTER_ENABLE) & CHANNEL_BIT) || (TCU32(FLAGS) & CHANNEL_FLAGS))
        return -1;

    frame_clock.originally_stopped = (TCU32(CLOCK_STOPPED) & CHANNEL_BIT) != 0;
    if (frame_clock.originally_stopped)
        TCU32(CLOCK_START) = CHANNEL_BIT;
    frame_clock.control = TCU16(CONTROL);
    if (frame_clock.control & PWM_ENABLE) {
        if (frame_clock.originally_stopped)
            TCU32(CLOCK_STOP) = CHANNEL_BIT;
        return -1;
    }

    frame_clock.full = TCU16(FULL);
    frame_clock.half = TCU16(HALF);
    frame_clock.counter = TCU16(COUNTER);
    frame_clock.mask = TCU32(IRQ_MASK) & CHANNEL_FLAGS;
    TCU32(IRQ_MASK_SET) = CHANNEL_FLAGS;
    write_timer(UINT16_MAX, UINT16_MAX / 2u, 0, CLOCK_RTC_DIV4);
    TCU32(FLAGS_CLEAR) = CHANNEL_FLAGS;
    TCU8(COUNTER_START) = CHANNEL_BIT;
    frame_clock.active = 1;
    frame_clock.ticks = 0;
    if (read_sample(&frame_clock.previous_second, &frame_clock.previous_count)) {
        h2_frame_clock_stop();
        return -1;
    }
    return 0;
}

int h2_frame_clock_read(uint64_t *ticks)
{
    uint32_t second;
    uint16_t count;
    if (!ticks || !frame_clock.active || !clock_running() || read_sample(&second, &count))
        return -1;

    uint32_t seconds_elapsed = second - frame_clock.previous_second;
    if (seconds_elapsed > INT32_MAX)
        return -1;

    /* RTC seconds and the counter use the same oscillator. Seconds disambiguate wraps. */
    uint64_t coarse = (uint64_t)seconds_elapsed * H2_FRAME_CLOCK_HZ;
    uint64_t elapsed = (uint16_t)(count - frame_clock.previous_count);
    uint64_t rounded = coarse + COUNTER_PERIOD / 2u;
    if (rounded >= elapsed)
        elapsed += (rounded - elapsed) & ~(uint64_t)(COUNTER_PERIOD - 1u);
    if (elapsed > coarse + H2_FRAME_CLOCK_HZ + 1u || coarse > elapsed + H2_FRAME_CLOCK_HZ + 1u)
        return -1;

    frame_clock.previous_second = second;
    frame_clock.previous_count = count;
    frame_clock.ticks += elapsed;
    *ticks = frame_clock.ticks;
    return 0;
}

void h2_frame_clock_stop(void)
{
    if (!frame_clock.active)
        return;
    frame_clock.active = 0;
    if (!clock_running())
        return;

    TCU8(COUNTER_STOP) = CHANNEL_BIT;
    write_timer(frame_clock.full, frame_clock.half, frame_clock.counter, frame_clock.control);
    TCU32(FLAGS_CLEAR) = CHANNEL_FLAGS;
    TCU32(IRQ_MASK_CLEAR) = CHANNEL_FLAGS & ~frame_clock.mask;
    if (frame_clock.originally_stopped)
        TCU32(CLOCK_STOP) = CHANNEL_BIT;
}
