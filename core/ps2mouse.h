#pragma once

#include "ps2dec.h"

#include <stdbool.h>
#include <stdint.h>

enum ps2mouse_status {
    PS2MOUSE_MORE,
    PS2MOUSE_REPORT,
    PS2MOUSE_BAD_PACKET,
};

struct ps2mouse {
    struct ps2dec dec;
    int16_t smooth_x;
    int16_t smooth_y;
    int8_t raw_x;
    int8_t raw_y;
    uint8_t smooth_level;
    bool pending_report;
};

struct ps2mouse_report {
    bool scroll;
    int8_t x;
    int8_t y;
};

struct ps2mouse_config {
    uint8_t smooth_level;
    int8_t deadzone;
    uint8_t keep;
    uint8_t out_div;
};

extern struct ps2mouse g_ps2mouse;

void ps2mouse_init(struct ps2mouse *m);
void ps2mouse_reset(struct ps2mouse *m);
void ps2mouse_smooth(struct ps2mouse *m, int8_t delta);
enum ps2mouse_status ps2mouse_feed(struct ps2mouse *m, uint8_t byte);
void ps2mouse_report(struct ps2mouse *m, struct ps2mouse_report *report);
void ps2mouse_config(const struct ps2mouse *m, struct ps2mouse_config *cfg);
