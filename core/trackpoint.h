#pragma once

#include "ps2dec.h"

#include <stdbool.h>
#include <stdint.h>

enum trackpoint_ps2_status {
    TRACKPOINT_PS2_MORE,
    TRACKPOINT_PS2_REPORT,
    TRACKPOINT_PS2_BAD_PACKET,
};

struct motion_xy {
    int16_t x;
    int16_t y;
};

struct trackpoint_delta {
    int16_t x;
    int16_t y;
};

enum { TRACKPOINT_HISTORY = 5, TRACKPOINT_LIMIT = 124 };

/* Estimates are Q8 counts/packet; output accumulators are Q16 counts. */
struct trackpoint_axis {
    int16_t estimate;
    int16_t history_value[TRACKPOINT_HISTORY];
    uint16_t history_time[TRACKPOINT_HISTORY];
    uint16_t rate;
    uint16_t remainder;
    uint8_t count;
    int8_t saturated_sign;
};

struct trackpoint {
    struct ps2dec dec;
    struct trackpoint_axis axis[2];
    int32_t pending[2];
    struct trackpoint_delta raw;
    uint16_t last_ms;
    bool have_time;
    bool pending_report;
    bool scrolling;
};

struct trackpoint_report {
    bool scroll;
    int8_t x;
    int8_t y;
};

extern struct trackpoint g_trackpoint;

void trackpoint_init(struct trackpoint *m);
void trackpoint_reset(struct trackpoint *m);
/* Discard a damaged transport stream while preserving the held scroll mode. */
void trackpoint_resync(struct trackpoint *m);
void trackpoint_scroll(struct trackpoint *m, bool enable);
enum trackpoint_ps2_status trackpoint_ps2feed(struct trackpoint *m,
                                              uint8_t byte);
void trackpoint_report(struct trackpoint *m, struct trackpoint_report *report);
/* Use the reception time of the completed packet, modulo 65536 ms. */
void trackpoint_report_at(struct trackpoint *m, uint16_t received_ms,
                          struct trackpoint_report *report);
/* Drain whole movement left over when one HID report cannot carry it all. */
bool trackpoint_drain(struct trackpoint *m, struct trackpoint_report *report);
/* Call during idle scans too: expire stale history without generating motion.
 */
void trackpoint_expire(struct trackpoint *m);
