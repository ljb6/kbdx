#include "error.h"
#include "now.h"
#include "trackpoint.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>

#define GAIN     49
#define LIMIT_Q8 (124 * 256)

struct totals {
    int32_t x, y;
};

static struct trackpoint_report
sample(struct trackpoint *m, uint16_t now, int16_t x, int16_t y,
       struct totals *total)
{
    struct trackpoint_report r;
    m->raw.x          = x;
    m->raw.y          = y;
    m->pending_report = true;
    trackpoint_report_at(m, now, &r);
    struct trackpoint_report first = r;
    do {
        assert(r.x >= -124 && r.y >= -124);
        total->x += r.x;
        total->y += r.y;
    } while (trackpoint_drain(m, &r));
    return first;
}

static int64_t
distance(const struct trackpoint *m, struct totals total, unsigned axis)
{
    return (int64_t)(axis ? total.y : total.x) * 65536 + m->pending[axis];
}

static void
test_packet_decoder(void)
{
    struct trackpoint m;
    struct trackpoint_report r;
    trackpoint_init(&m);
    assert(trackpoint_ps2feed(&m, 0x08) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 5) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 3) == TRACKPOINT_PS2_REPORT);
    trackpoint_report_at(&m, 100, &r);
    assert(!r.scroll && r.x == 0 && r.y == 0);
    assert(m.pending[0] == -5 * GAIN * 256);
    assert(m.pending[1] == 3 * GAIN * 256);
    assert(!m.pending_report);
    /* Exercise packet feeding and report access in scroll mode too. Small
     * deltas stay in fractional carry rather than disappearing. */
    trackpoint_scroll(&m, true);
    assert(trackpoint_ps2feed(&m, 0x08) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0x32) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0x1e) == TRACKPOINT_PS2_REPORT);
    trackpoint_report_at(&m, 101, &r);
    assert(r.scroll && r.x == 0 && r.y == 0);
    assert(m.pending[0] == 50 * GAIN * 8);
    assert(m.pending[1] == 30 * GAIN * 8);
    trackpoint_scroll(&m, false);
    /* Overflow invalidates continuation; it is not a measured zero sample. */
    assert(trackpoint_ps2feed(&m, 0xc8) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0) == TRACKPOINT_PS2_BAD_PACKET);
    assert(!m.have_time && m.pending[0] == 0);
    /* A framing error still leaves the decoder able to find a header. */
    assert(trackpoint_ps2feed(&m, 0x01) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0x18) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0x22) == TRACKPOINT_PS2_BAD_PACKET);
    assert(trackpoint_ps2feed(&m, 0x23) == TRACKPOINT_PS2_REPORT);
}

static void
test_transport_resync_preserves_scroll(void)
{
    struct trackpoint m;
    struct trackpoint_report r;
    trackpoint_init(&m);
    trackpoint_scroll(&m, true);
    m.pending[0]       = 65536;
    m.have_time        = true;
    m.axis[0].estimate = 100;
    assert(trackpoint_ps2feed(&m, 0x08) == TRACKPOINT_PS2_MORE);

    trackpoint_resync(&m);
    assert(m.scrolling && !m.have_time && !m.pending_report);
    assert(m.axis[0].estimate == 0 && m.pending[0] == 0);
    assert(!trackpoint_drain(&m, &r));
    assert(trackpoint_ps2feed(&m, 0x08) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0) == TRACKPOINT_PS2_REPORT);
    trackpoint_report_at(&m, 100, &r);
    assert(r.scroll && r.x == 0 && r.y == 0);

    kbdx_error_reset();
    assert(trackpoint_ps2feed(&m, 0xc8) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0) == TRACKPOINT_PS2_MORE);
    assert(trackpoint_ps2feed(&m, 0) == TRACKPOINT_PS2_BAD_PACKET);
    assert(kbdx_error_count(KBDX_ERROR_PS2_PACKET) == 1);
}

static void
test_measured_distance_is_conserved(void)
{
    struct trackpoint a, b;
    struct totals ta = {0}, tb = {0};
    trackpoint_init(&a);
    trackpoint_init(&b);
    sample(&a, 0, 0, 0, &ta);
    sample(&b, 0, 0, 0, &tb);
    /* Same 100 raw counts, repackaged at different rates and sizes. */
    for (unsigned i = 1; i <= 100; ++i)
        sample(&a, i, 1, -1, &ta);
    for (unsigned i = 1; i <= 10; ++i)
        sample(&b, i * 10, 10, -10, &tb);
    assert(distance(&a, ta, 0) == (int64_t)100 * GAIN * 256);
    assert(distance(&a, ta, 0) == distance(&b, tb, 0));
    assert(distance(&a, ta, 1) == distance(&b, tb, 1));
    /* Equal reception timestamps preserve deltas, without invented growth. */
    sample(&b, 100, 1, 0, &tb);
    assert(distance(&b, tb, 0) == (int64_t)101 * GAIN * 256);
}

static void
test_saturation_time_and_distance(void)
{
    const unsigned steps[]    = {1, 4, 5, 10, 23};
    int16_t expected_estimate = 0;
    int64_t previous_distance = INT64_MAX;
    for (unsigned mode = 0; mode < sizeof(steps) / sizeof(steps[0]); ++mode) {
        struct trackpoint m;
        struct totals t = {0};
        trackpoint_init(&m);
        /* First packet needs no made-up reference interval. */
        sample(&m, 4, 124, 0, &t);
        int16_t boundary = m.axis[0].estimate;
        assert(boundary == 124 * GAIN);
        unsigned now = 4;
        while (now < 604) {
            unsigned dt = steps[mode];
            if (now + dt > 604)
                dt = 604 - now;
            now += dt;
            int64_t before = distance(&m, t, 0);
            sample(&m, now, 124, 0, &t);
            /* Emit the estimate once, without integrating it over dt. */
            assert(distance(&m, t, 0) - before ==
                   (int64_t)m.axis[0].estimate * 256);
        }
        int gap = LIMIT_Q8 - boundary;
        assert(m.axis[0].estimate > boundary + gap * 89 / 100);
        assert(m.axis[0].estimate < boundary + gap * 91 / 100);
        if (!mode)
            expected_estimate = m.axis[0].estimate;
        else
            assert(m.axis[0].estimate == expected_estimate);
        /* Same rise at the same elapsed time, fewer output packets. */
        assert(distance(&m, t, 0) < previous_distance);
        previous_distance = distance(&m, t, 0);
    }
}

static void
test_history_uses_time(void)
{
    struct trackpoint a, b;
    struct totals ta = {0}, tb = {0};
    trackpoint_init(&a);
    trackpoint_init(&b);
    sample(&a, 0, 0, 0, &ta);
    sample(&b, 0, 0, 0, &tb);
    /* Same packet values, rising twice as quickly in b. */
    for (unsigned i = 1; i <= 5; ++i) {
        sample(&a, i * 4, i * 8, 0, &ta);
        sample(&b, i * 2, i * 8, 0, &tb);
    }
    sample(&a, 24, 124, 0, &ta);
    sample(&b, 14, 124, 0, &tb);
    assert(b.axis[0].rate > a.axis[0].rate);
    /* Stale, steep history must not influence a later clipped interval. */
    struct trackpoint c;
    struct totals tc = {0};
    trackpoint_init(&c);
    sample(&c, 0, 0, 0, &tc);
    sample(&c, 4, 124, 0, &tc);
    uint16_t minimum_rate = c.axis[0].rate;
    sample(&a, 70, 0, 0, &ta);
    sample(&a, 74, 124, 0, &ta);
    assert(a.axis[0].rate == minimum_rate);
}

static void
test_diagonal_packet_cap(void)
{
    struct trackpoint m;
    struct totals t = {0};
    trackpoint_init(&m);
    sample(&m, 0, 0, 0, &t);
    sample(&m, 4, 124, 124, &t);
    for (unsigned i = 8; i <= 1000; i += 4)
        sample(&m, i, 124, 124, &t);
    int64_t before_x = distance(&m, t, 0), before_y = distance(&m, t, 1);
    sample(&m, 1004, 124, 124, &t);
    int64_t dx      = (distance(&m, t, 0) - before_x) / 256;
    int64_t dy      = (distance(&m, t, 1) - before_y) / 256;
    int64_t maximum = LIMIT_Q8;
    assert(dx * dx + dy * dy <= maximum * maximum);
    assert(dx == dy && dx > 0);
    /* The packet limit also applies before either axis clips. */
    trackpoint_reset(&m);
    t = (struct totals){0};
    sample(&m, 0, 0, 0, &t);
    sample(&m, 1, 123, 123, &t);
    dx = distance(&m, t, 0) / 256;
    dy = distance(&m, t, 1) / 256;
    assert(dx * dx + dy * dy <= LIMIT_Q8 * LIMIT_Q8);
}

static void
test_idle_release_reversal_and_modes(void)
{
    struct trackpoint m;
    struct totals t = {0};
    trackpoint_init(&m);
    sample(&m, 0, 0, 0, &t);
    sample(&m, 4, 124, 0, &t);
    sample(&m, 24, 124, 0, &t);
    assert(m.axis[0].estimate > 0);
    struct trackpoint_report r = sample(&m, 28, 0, 0, &t);
    assert(r.x == 0 && m.axis[0].estimate == 0);
    sample(&m, 32, 124, 0, &t);
    sample(&m, 36, -124, 0, &t);
    assert(m.axis[0].estimate == -(124 * GAIN));
    int64_t before = distance(&m, t, 0);
    test_set_millis(136);
    trackpoint_expire(&m);
    assert(!m.have_time && m.axis[0].count == 0);
    trackpoint_report(&m, &r);
    assert(r.x == 0 && distance(&m, t, 0) == before);
    /* A first packet after a long gap contributes only measured distance. */
    sample(&m, 2000, 124, 0, &t);
    assert(distance(&m, t, 0) - before == (int64_t)124 * GAIN * 256);
    trackpoint_scroll(&m, true);
    assert(m.pending[0] == 0 && !m.have_time);
    t = (struct totals){0};
    for (unsigned i = 0; i < 256; ++i)
        sample(&m, 2000 + i * 4, 1, 1, &t);
    assert(distance(&m, t, 0) == -(int64_t)256 * GAIN * 8);
    assert(distance(&m, t, 1) == (int64_t)256 * GAIN * 8);
    trackpoint_reset(&m);
    assert(!m.scrolling && !m.have_time && m.pending[0] == 0);
}

static void
test_wrap_and_buffered_reception(void)
{
    struct trackpoint a, b;
    struct totals ta = {0}, tb = {0};
    trackpoint_init(&a);
    trackpoint_init(&b);
    test_set_millis(500); /* processing time must not replace reception time */
    for (unsigned t = 0; t <= 200; t += 4) {
        sample(&a, t, t ? 124 : 0, 0, &ta);
        sample(&b, (uint16_t)(65500u + t), t ? 124 : 0, 0, &tb);
    }
    assert(a.axis[0].estimate == b.axis[0].estimate);
    assert(distance(&a, ta, 0) == distance(&b, tb, 0));
    int16_t estimate = a.axis[0].estimate;
    int64_t before   = distance(&a, ta, 0);
    uint16_t rate    = a.axis[0].rate;
    sample(&a, 200, 124, 0, &ta);
    assert(a.axis[0].estimate == estimate && a.axis[0].rate == rate);
    assert(distance(&a, ta, 0) - before == (int64_t)estimate * 256);
}

static void
test_mixed_axes_and_transport_backlog(void)
{
    struct trackpoint m;
    struct totals t = {0};
    trackpoint_init(&m);
    sample(&m, 0, 0, 0, &t);
    sample(&m, 4, 124, 0, &t);
    int64_t before = distance(&m, t, 1);
    sample(&m, 17, 124, 17, &t);
    assert(distance(&m, t, 1) - before == (int64_t)17 * GAIN * 256);
    for (unsigned i = 21; i < 1000; i += 4)
        sample(&m, i, 124, 0, &t);
    before                     = distance(&m, t, 0);
    struct trackpoint_report r = sample(&m, 1050, 124, 0, &t);
    assert(r.x > 0 && r.x <= 124);
    assert(distance(&m, t, 0) - before <= (int64_t)124 * 65536);
    /* Output draining still preserves a queued backlog independently of
     * the single-packet cap. */
    m.pending[0] = 300L * 65536 + 123;
    int total    = 0;
    while (trackpoint_drain(&m, &r))
        total += r.x;
    assert(total == 300 && m.pending[0] == 123);
    assert(m.pending[0] >= 0 && m.pending[0] < 65536);
}

static void
test_deterministic_streams(void)
{
    struct trackpoint a, b;
    struct totals ta = {0}, tb = {0};
    uint32_t rng = 12345;
    uint16_t now = 0;
    trackpoint_init(&a);
    trackpoint_init(&b);
    for (unsigned i = 0; i < 100000; ++i) {
        rng         = rng * UINT32_C(1664525) + UINT32_C(1013904223);
        unsigned dt = (rng >> 16) % 130;
        now         = (uint16_t)(now + dt);
        int16_t x   = (int16_t)((rng >> 8) % 301) - 150;
        rng         = rng * UINT32_C(1664525) + UINT32_C(1013904223);
        int16_t y   = (int16_t)((rng >> 8) % 301) - 150;
        if (i % 100 < 20)
            x = y = 124;
        bool scroll = i % 5000 >= 2500;
        trackpoint_scroll(&a, scroll);
        trackpoint_scroll(&b, scroll);
        int64_t before_x = distance(&a, ta, 0);
        int64_t before_y = distance(&a, ta, 1);
        sample(&a, now, x, y, &ta);
        int64_t dx = distance(&a, ta, 0) - before_x;
        int64_t dy = distance(&a, ta, 1) - before_y;
        int64_t limit = (int64_t)LIMIT_Q8 * (scroll ? 8 : 256);
        assert(dx * dx + dy * dy <= limit * limit);
        sample(&b, now, -x, -y, &tb);
        assert(distance(&a, ta, 0) == -distance(&b, tb, 0));
        assert(distance(&a, ta, 1) == -distance(&b, tb, 1));
        for (unsigned axis = 0; axis < 2; ++axis) {
            assert(a.axis[axis].count <= TRACKPOINT_HISTORY);
            assert(a.axis[axis].estimate >= -LIMIT_Q8);
            assert(a.axis[axis].estimate <= LIMIT_Q8);
            assert(a.pending[axis] > -65536 && a.pending[axis] < 65536);
        }
    }
}

int
main(void)
{
    test_packet_decoder();
    test_transport_resync_preserves_scroll();
    test_measured_distance_is_conserved();
    test_saturation_time_and_distance();
    test_history_uses_time();
    test_diagonal_packet_cap();
    test_idle_release_reversal_and_modes();
    test_wrap_and_buffered_reception();
    test_mixed_axes_and_transport_backlog();
    test_deterministic_streams();
    puts(
        "OK: TrackPoint timing, distance, history, limits, transport and "
        "reset");
    return 0;
}
