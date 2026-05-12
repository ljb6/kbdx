#include "ps2mouse.h"

#include <assert.h>
#include <stdio.h>

static void
feed_packet(struct ps2mouse *m, uint8_t hdr, uint8_t x, uint8_t y)
{
    assert(ps2mouse_feed(m, hdr) == PS2MOUSE_MORE);
    assert(ps2mouse_feed(m, x) == PS2MOUSE_MORE);
    assert(ps2mouse_feed(m, y) == PS2MOUSE_REPORT);
}

static void
test_init_defaults(void)
{
    struct ps2mouse m;

    ps2mouse_init(&m);
    assert(m.smooth_level == 2);
    assert(m.smooth_x == 0);
    assert(m.smooth_y == 0);
    assert(m.raw_x == 0);
    assert(m.raw_y == 0);
    assert(!m.pending_report);
}

static void
test_unsmoothed_report(void)
{
    struct ps2mouse m;
    struct ps2mouse_report report;

    ps2mouse_init(&m);
    ps2mouse_smooth(&m, -2);

    feed_packet(&m, 0x08, 0x05, 0x03);
    ps2mouse_report(&m, &report);

    assert(!report.scroll);
    assert(report.x == -5);
    assert(report.y == 3);
    assert(!m.pending_report);
}

static void
test_bad_packet_recovery(void)
{
    struct ps2mouse m;
    struct ps2mouse_report report;

    ps2mouse_init(&m);
    ps2mouse_smooth(&m, -2);

    assert(ps2mouse_feed(&m, 0x01) == PS2MOUSE_MORE);
    assert(ps2mouse_feed(&m, 0x18) == PS2MOUSE_MORE);
    assert(ps2mouse_feed(&m, 0x22) == PS2MOUSE_BAD_PACKET);
    assert(!m.pending_report);

    assert(ps2mouse_feed(&m, 0x23) == PS2MOUSE_REPORT);
    ps2mouse_report(&m, &report);

    assert(!report.scroll);
    assert(report.x == -34);
    assert(report.y == 35);
}

static void
test_reset_clears_pending_state(void)
{
    struct ps2mouse m;
    struct ps2mouse_report report;

    ps2mouse_init(&m);
    ps2mouse_smooth(&m, -2);

    feed_packet(&m, 0x08, 0x05, 0x03);
    ps2mouse_reset(&m);
    ps2mouse_report(&m, &report);

    assert(!report.scroll);
    assert(report.x == 0);
    assert(report.y == 0);
    assert(!m.pending_report);
}

static void
test_smooth_clamps_and_resets_accumulators(void)
{
    struct ps2mouse m;
    struct ps2mouse_report report;

    ps2mouse_init(&m);
    ps2mouse_smooth(&m, 100);
    assert(m.smooth_level == 4);

    ps2mouse_smooth(&m, -100);
    assert(m.smooth_level == 0);

    ps2mouse_init(&m);
    feed_packet(&m, 0x08, 0x03, 0x00);
    ps2mouse_report(&m, &report);
    assert(m.smooth_x != 0 || m.smooth_y == 0);

    ps2mouse_smooth(&m, 1);
    assert(m.smooth_level == 3);
    assert(m.smooth_x == 0);
    assert(m.smooth_y == 0);
}

int
main(void)
{
    test_init_defaults();
    test_unsmoothed_report();
    test_bad_packet_recovery();
    test_reset_clears_pending_state();
    test_smooth_clamps_and_resets_accumulators();

    puts("OK");
    return 0;
}
