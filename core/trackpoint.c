#include "trackpoint.h"

#include "config.h"
#include "error.h"
#include "isqrt.h"
#include "now.h"

#include <limits.h>
#include <string.h>

#define Q8              256
#define PACKET_LIMIT_Q8 (TRACKPOINT_LIMIT * Q8)
#define IDLE_MS         100
#define HISTORY_MS      40

struct motion_orientation {
    int8_t x, y;
};
struct motion_config {
    uint16_t input_damp;           /* Q8 output counts per input count */
    uint16_t rise_time_ms;         /* minimum-rate 90% rise time */
    uint16_t fastest_rise_time_ms; /* history boost's 90% rise-time floor; 0
                                      disables */
    struct motion_orientation orientation;
    uint16_t output_scale; /* Q8, normally 256 pointer / 8 scroll */
};
#ifndef KBDX_TRACKPOINT_POINTER_CONFIG
#define KBDX_TRACKPOINT_POINTER_CONFIG {49, 600, 400, {1, 1}, 256}
#endif
#ifndef KBDX_TRACKPOINT_SCROLL_CONFIG
#define KBDX_TRACKPOINT_SCROLL_CONFIG {49, 600, 400, {-1, 1}, 8}
#endif
static const struct motion_config pointer_config =
    KBDX_TRACKPOINT_POINTER_CONFIG;
static const struct motion_config scroll_config = KBDX_TRACKPOINT_SCROLL_CONFIG;
struct trackpoint g_trackpoint;

static const struct motion_config *
config(const struct trackpoint *m)
{
    return m->scrolling ? &scroll_config : &pointer_config;
}

static int16_t
bounded(int32_t x, int16_t limit)
{
    return x < -limit ? -limit : x > limit ? limit : (int16_t)x;
}

static int16_t
absolute(int16_t x)
{
    return x < 0 ? -x : x;
}

static struct motion_xy
limit_vector(struct motion_xy v, uint32_t maximum)
{
    uint32_t squared =
        (uint32_t)((int32_t)v.x * v.x) + (uint32_t)((int32_t)v.y * v.y);
    if (maximum >= 46341 || squared <= maximum * maximum)
        return v;
    /* Rounding length upward makes the scaled vector conservatively shorter. */
    uint32_t length = isqrt_ceil(squared);
    v.x = (int16_t)((int32_t)v.x * (int32_t)maximum / (int32_t)length);
    v.y = (int16_t)((int32_t)v.y * (int32_t)maximum / (int32_t)length);
    return v;
}

static void
clear_motion(struct trackpoint *m)
{
    memset(m->axis, 0, sizeof(m->axis));
    m->pending[0] = m->pending[1] = 0;
    m->have_time                  = false;
}

void
trackpoint_init(struct trackpoint *m)
{
    if (!m)
        return;
    memset(m, 0, sizeof(*m));
    ps2dec_init(&m->dec);
}

void
trackpoint_reset(struct trackpoint *m)
{
    trackpoint_init(m);
}

void
trackpoint_resync(struct trackpoint *m)
{
    if (!m)
        return;
    clear_motion(m);
    ps2dec_init(&m->dec);
    m->raw.x = m->raw.y = 0;
    m->pending_report   = false;
}

void
trackpoint_scroll(struct trackpoint *m, bool enable)
{
    if (!m || m->scrolling == enable)
        return;
    clear_motion(m);
    m->pending_report = false;
    m->scrolling      = enable;
}

static void
expire_at(struct trackpoint *m, uint16_t now)
{
    if (m && m->have_time && (uint16_t)(now - m->last_ms) >= IDLE_MS) {
        /* No extrapolation across silence. Keep already measured distance. */
        memset(m->axis, 0, sizeof(m->axis));
        m->have_time = false;
    }
}

void
trackpoint_expire(struct trackpoint *m)
{
    expire_at(m, millis());
}

static void
remember(struct trackpoint_axis *axis, int16_t value, uint16_t now)
{
    unsigned keep = 0;
    for (unsigned i = 0; i < axis->count; ++i) {
        if ((uint16_t)(now - axis->history_time[i]) <= HISTORY_MS) {
            axis->history_value[keep]  = axis->history_value[i];
            axis->history_time[keep++] = axis->history_time[i];
        }
    }
    /* Equal timestamps carry distance but cannot supply a derivative. */
    if (keep && axis->history_time[keep - 1] == now) {
        axis->history_value[keep - 1] = value;
        axis->count                   = (uint8_t)keep;
        return;
    }
    if (keep == TRACKPOINT_HISTORY) {
        --keep;
        memmove(axis->history_value, axis->history_value + 1,
                keep * sizeof(axis->history_value[0]));
        memmove(axis->history_time, axis->history_time + 1,
                keep * sizeof(axis->history_time[0]));
    }
    axis->history_value[keep] = value;
    axis->history_time[keep]  = now;
    axis->count               = (uint8_t)(keep + 1);
}

/* Q16 fraction of the gap closed in ONE MILLISECOND, selected once at entry.
 * Timestamp regression gives counts/packet/ms; slope/gap gives lambda/ms.
 * k = lambda/(1+lambda/2) is a [1/1] approximation to 1-exp(-lambda).
 * Only the estimate advances with time. Emit it once per received packet. */
static uint16_t
select_rate(const struct trackpoint_axis *axis, int sign, int16_t boundary,
            const struct motion_config *cfg, uint16_t now)
{
    uint32_t lambda =
        UINT32_C(150902) / (cfg->rise_time_ms ? cfg->rise_time_ms : 1);
    int32_t st = 0, sy = 0, stt = 0, sty = 0, n = 0;
    for (unsigned i = 0; i < axis->count; ++i) {
        uint16_t age = (uint16_t)(now - axis->history_time[i]);
        if (age > HISTORY_MS)
            continue;
        int32_t t = -(int32_t)age, y = axis->history_value[i];
        ++n;
        st += t;
        sy += y;
        stt += t * t;
        sty += t * y;
    }
    int32_t numerator   = sign * (n * sty - st * sy);
    int32_t denominator = n * stt - st * st;
    int32_t gap         = PACKET_LIMIT_Q8 - boundary;
    if (n >= 2 && numerator > 0 && denominator > 0 && gap > 0) {
        int64_t slope_rate =
            ((int64_t)numerator * 65536) / ((int64_t)denominator * gap);
        if (slope_rate > 32767)
            slope_rate = 32767;
        if ((uint32_t)slope_rate > lambda)
            lambda = (uint32_t)slope_rate;
    }
    /* A steep incoming slope must respect the board's configured rise limit. */
    if (cfg->fastest_rise_time_ms) {
        uint32_t ceiling = UINT32_C(150902) / cfg->fastest_rise_time_ms;
        if (lambda > ceiling)
            lambda = ceiling;
    }
    /* <= 0.5/ms also bounds the approximation and all following products. */
    if (lambda > 32767)
        lambda = 32767;
    return (uint16_t)((lambda << 16) / (65536 + lambda / 2));
}

static int16_t
advance(struct trackpoint_axis *axis)
{
    uint16_t gap     = (uint16_t)(PACKET_LIMIT_Q8 - absolute(axis->estimate));
    uint32_t product = (uint32_t)axis->rate * gap + axis->remainder;
    uint16_t step    = (uint16_t)(product >> 16);
    axis->remainder  = (uint16_t)product;
    axis->estimate += (int16_t)(axis->saturated_sign * (int16_t)step);
    return axis->estimate;
}

static void
add_distance(struct trackpoint *m, int32_t x, int32_t y)
{
    uint16_t scale = config(m)->output_scale;
    /* Carry lives AFTER output scaling. Bound backlog; normal callers drain
     * every packet. One packet contributes at most 124 counts before scale. */
    const int32_t limit = INT32_C(1073741823);
    int32_t amount[2]   = {x * scale, y * scale};
    for (unsigned i = 0; i < 2; ++i) {
        int32_t next  = m->pending[i] + amount[i];
        m->pending[i] = next < -limit ? -limit : next > limit ? limit : next;
    }
}

bool
trackpoint_drain(struct trackpoint *m, struct trackpoint_report *report)
{
    if (!m || !report)
        return false;
    report->scroll = m->scrolling;
    report->x      = (int8_t)bounded(m->pending[0] / 65536, 127);
    report->y      = (int8_t)bounded(m->pending[1] / 65536, 127);
    m->pending[0] -= (int32_t)report->x * 65536;
    m->pending[1] -= (int32_t)report->y * 65536;
    return report->x != 0 || report->y != 0;
}

void
trackpoint_report(struct trackpoint *m, struct trackpoint_report *report)
{
    trackpoint_report_at(m, millis(), report);
}

void
trackpoint_report_at(struct trackpoint *m, uint16_t now,
                     struct trackpoint_report *report)
{
    if (!m || !report)
        return;
    if (!m->pending_report) {
        (void)trackpoint_drain(m, report);
        return;
    }
    expire_at(m, now);
    uint16_t dt = m->have_time ? (uint16_t)(now - m->last_ms) : 0;
    const struct motion_config *cfg = config(m);
    struct motion_xy motion;
    int16_t raw[2]         = {m->raw.x * cfg->orientation.x,
                              m->raw.y * cfg->orientation.y};
    int16_t *components[2] = {&motion.x, &motion.y};
    for (unsigned i = 0; i < 2; ++i) {
        raw[i]           = bounded(raw[i], TRACKPOINT_LIMIT);
        int16_t measured = (int16_t)((int32_t)raw[i] * cfg->input_damp);
        struct trackpoint_axis *axis = &m->axis[i];
        int sign                     = raw[i] < 0 ? -1 : 1;
        bool clipped                 = absolute(raw[i]) == TRACKPOINT_LIMIT;
        bool continuing =
            m->have_time && clipped && axis->saturated_sign == sign;
        if (continuing) {
            /* Elapsed time controls buildup, never the emitted distance.
             * Same-timestamp packets emit the same estimate without a rise. */
            for (uint16_t ms = 0; ms < dt; ++ms)
                advance(axis);
        } else {
            if (clipped) {
                axis->rate =
                    select_rate(axis, sign, absolute(measured), cfg, now);
                axis->count = 0;
            } else
                remember(axis, measured, now);
            axis->estimate  = measured;
            axis->remainder = 0;
        }
        axis->saturated_sign = clipped ? sign : 0;
        *components[i]       = axis->estimate;
    }
    motion = limit_vector(motion, PACKET_LIMIT_Q8);
    add_distance(m, motion.x, motion.y);
    m->last_ms        = now;
    m->have_time      = true;
    m->pending_report = false;
    (void)trackpoint_drain(m, report);
}

enum trackpoint_ps2_status
trackpoint_ps2feed(struct trackpoint *m, uint8_t byte)
{
    if (!m)
        return TRACKPOINT_PS2_BAD_PACKET;
    enum ps2dec_result result = ps2dec_feed(&m->dec, byte);
    if (result == PS2DEC_MORE)
        return TRACKPOINT_PS2_MORE;
    if (result == PS2DEC_BAD_PACKET || (ps2dec_hdr(&m->dec) & 0xc0u)) {
        kbdx_error_record(KBDX_ERROR_PS2_PACKET);
        clear_motion(m);
        m->pending_report = false;
        return TRACKPOINT_PS2_BAD_PACKET;
    }
    m->raw.x          = -(int16_t)(int8_t)ps2dec_x(&m->dec);
    m->raw.y          = (int8_t)ps2dec_y(&m->dec);
    m->pending_report = true;
    return TRACKPOINT_PS2_REPORT;
}
