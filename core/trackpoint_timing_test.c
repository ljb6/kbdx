/* Independent host oracle for the firmware's elapsed-time saturation rise.
 * Floating-point reference calculations are confined to this test. */
#include "trackpoint.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static double
step(struct trackpoint *m, uint16_t ms, int raw)
{
    struct trackpoint_report r;
    m->raw.x          = raw;
    m->raw.y          = 0;
    m->pending_report = true;
    trackpoint_report_at(m, ms, &r);
    double total = 0;
    do {
        total += r.x;
    } while (trackpoint_drain(m, &r));
    return total;
}

int
main(void)
{
    const unsigned intervals[] = {1, 4, 10, 17, 37};
    int16_t first_estimate     = 0;
    for (unsigned i = 0; i < sizeof(intervals) / sizeof(intervals[0]); ++i) {
        struct trackpoint m;
        trackpoint_init(&m);
        double total          = step(&m, 4, 124);
        double boundary       = 124 * 49 / 256.0;
        double expected_total = boundary;
        double lambda         = log(10) / 600; /* per ms */
        unsigned now          = 4;
        while (now < 604) {
            unsigned dt = intervals[i];
            if (now + dt > 604)
                dt = 604 - now;
            now += dt;
            total += step(&m, now, 124);
            /* Each packet emits its endpoint estimate, once. */
            expected_total += 124 - (124 - boundary) * exp(-lambda * (now - 4));
        }
        total += m.pending[0] / 65536.0;
        double expected = 124 - (124 - boundary) * exp(-lambda * 600);
        double actual   = m.axis[0].estimate / 256.0;
        assert(fabs(actual - expected) < 0.15);
        /* Q16 rate and Q8 estimate rounding accumulate once per packet. */
        unsigned packets = 1 + (600 + intervals[i] - 1) / intervals[i];
        assert(fabs(total - expected_total) < packets * 0.15);
        if (!i)
            first_estimate = m.axis[0].estimate;
        assert(m.axis[0].estimate == first_estimate);
        printf(
            "interval %2u ms: estimate %.5f counts/packet; "
            "analytic error %.5f; emitted %.5f counts\n",
            intervals[i], actual, actual - expected, total);
    }
    puts(
        "PASS: elapsed-time rise agrees with the independent exponential; "
        "each packet emits once");
    return 0;
}
