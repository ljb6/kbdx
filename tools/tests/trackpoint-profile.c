/* Check active motion processing with CLI-generated settings. */
#include "trackpoint.h"
#include <assert.h>

static void sample(struct trackpoint *m, unsigned ms, int raw)
{
    struct trackpoint_report report;
    m->raw.x = m->scrolling ? -raw : raw;
    m->raw.y = 0;
    m->pending_report = true;
    trackpoint_report_at(m, ms, &report);
    while (trackpoint_drain(m, &report)) {}
}

static void check_rise(int steep, int scroll, unsigned cadence)
{
    struct trackpoint m;
    trackpoint_init(&m);
    if (scroll) trackpoint_scroll(&m, true);
    sample(&m, 0, 0);
    unsigned start = 4;
    if (steep) {
        for (unsigned i = 1; i <= 5; ++i) sample(&m, i*4, i*20);
        start = 24;
    }
    sample(&m, start, 124);
    int boundary = m.axis[0].estimate;
    assert(boundary == 124*EXPECTED_GAIN);
    int gap = 124*256 - boundary;
    for (unsigned elapsed = cadence; elapsed <= 200; elapsed += cadence)
        sample(&m, start+elapsed, 124);
    int rise = m.axis[0].estimate - boundary;
    if (gap) {
        assert(rise > gap*50/100 && rise < gap*70/100);
        if (steep) assert(rise > gap*65/100);
        else assert(rise < gap*60/100);
    }
    for (unsigned elapsed = 200+cadence; elapsed <= 600; elapsed += cadence)
        sample(&m, start+elapsed, 124);
    if (gap) assert(m.axis[0].estimate-boundary > gap*89/100);
    assert(m.axis[0].estimate <= 124*256);
    /* A duplicate timestamp emits the current estimate without advancing. */
    int estimate = m.axis[0].estimate;
    sample(&m, start+600, 124);
    assert(m.axis[0].estimate == estimate);
    /* Near the ceiling, diagonal packets obey the shared circular cap.
     * Compare exact Q16 distance, including fractional output carry. */
    int32_t carry_x = m.pending[0], carry_y = m.pending[1];
    struct trackpoint_report report;
    m.raw.x = m.scrolling ? -124 : 124;
    m.raw.y = 124;
    m.pending_report = true;
    trackpoint_report_at(&m, start+604, &report);
    int32_t dx = (int32_t)report.x*65536 + m.pending[0] - carry_x;
    int32_t dy = (int32_t)report.y*65536 + m.pending[1] - carry_y;
    int64_t limit = (int64_t)124*256*(scroll ? SCROLL_SCALE : 256);
    assert((int64_t)dx*dx + (int64_t)dy*dy <= limit*limit);
    assert(report.scroll == (scroll != 0));
    /* Release returns to measured zero immediately. */
    sample(&m, start+608, 0);
    assert(m.axis[0].estimate == 0);
}

int main(void) {
    unsigned cadences[] = {1,4,5,10};
    for (unsigned i=0; i<4; ++i)
        for (int steep=0; steep<2; ++steep)
            for (int scroll=0; scroll<2; ++scroll)
                check_rise(steep, scroll, cadences[i]);
    return 0;
}
