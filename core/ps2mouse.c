#include "ps2mouse.h"

#include <stdint.h>

struct smooth_cfg {
    int8_t deadzone;
    uint8_t keep;
    uint8_t out_div;
};

static const struct smooth_cfg g_smooth_cfgs[] = {
    {.deadzone = 0, .keep = 0, .out_div = 1},
    {.deadzone = 0, .keep = 1, .out_div = 2},
    {.deadzone = 1, .keep = 3, .out_div = 4},
    {.deadzone = 1, .keep = 5, .out_div = 6},
    {.deadzone = 2, .keep = 7, .out_div = 8},
};

#define SMOOTH_CFG_MAX_IDX                                                   \
    ((int16_t)(sizeof(g_smooth_cfgs) / sizeof(g_smooth_cfgs[0])) - 1)

struct ps2mouse g_ps2mouse;

void
ps2mouse_init(struct ps2mouse *m)
{
    if (!m)
        return;
    ps2dec_init(&m->dec);
    m->smooth_level = 2;
    m->raw_x = 0;
    m->raw_y = 0;
    m->pending_report = false;
    m->smooth_x = 0;
    m->smooth_y = 0;
}

void
ps2mouse_reset(struct ps2mouse *m)
{
    if (!m)
        return;
    ps2dec_init(&m->dec);
    m->raw_x = 0;
    m->raw_y = 0;
    m->pending_report = false;
    m->smooth_x = 0;
    m->smooth_y = 0;
}

void
ps2mouse_smooth(struct ps2mouse *m, int8_t delta)
{
    if (!m || delta == 0)
        return;

    int16_t next = (int16_t)m->smooth_level + delta;
    if (next < 0)
        next = 0;
    if (next > SMOOTH_CFG_MAX_IDX)
        next = SMOOTH_CFG_MAX_IDX;
    if ((uint8_t)next == m->smooth_level)
        return;

    m->smooth_level = (uint8_t)next;
    m->smooth_x = 0;
    m->smooth_y = 0;
}

enum ps2mouse_status
ps2mouse_feed(struct ps2mouse *m, uint8_t byte)
{
    if (!m)
        return PS2MOUSE_BAD_PACKET;

    switch (ps2dec_feed(&m->dec, byte)) {
        case PS2DEC_MORE:
            return PS2MOUSE_MORE;
        case PS2DEC_BAD_PACKET:
            m->pending_report = false;
            return PS2MOUSE_BAD_PACKET;
        case PS2DEC_PACKET:
            break;
    }

    uint8_t hdr = ps2dec_hdr(&m->dec);
    if ((hdr & 0x08u) == 0) {
        m->pending_report = false;
        return PS2MOUSE_BAD_PACKET;
    }

    if ((hdr & 0xC0u) != 0) {
        m->raw_x = 0;
        m->raw_y = 0;
    } else {
        m->raw_x = (int8_t)(-((int8_t)ps2dec_x(&m->dec)));
        m->raw_y = (int8_t)(ps2dec_y(&m->dec));
    }
    m->pending_report = true;
    return PS2MOUSE_REPORT;
}

void
ps2mouse_report(struct ps2mouse *m, struct ps2mouse_report *report)
{
    if (!m || !report)
        return;

    const struct smooth_cfg *cfg = &g_smooth_cfgs[m->smooth_level];
    int8_t dx = m->pending_report ? m->raw_x : 0;
    int8_t dy = m->pending_report ? m->raw_y : 0;

    if (dx >= -(int8_t)cfg->deadzone && dx <= (int8_t)cfg->deadzone)
        dx = 0;
    if (dy >= -(int8_t)cfg->deadzone && dy <= (int8_t)cfg->deadzone)
        dy = 0;

    m->smooth_x = (int16_t)((m->smooth_x * cfg->keep +
                             ((int16_t)dx * cfg->out_div)) /
                            (cfg->keep + 1));
    m->smooth_y = (int16_t)((m->smooth_y * cfg->keep +
                             ((int16_t)dy * cfg->out_div)) /
                            (cfg->keep + 1));

    report->scroll = false;
    report->x = (int8_t)(m->smooth_x / cfg->out_div);
    report->y = (int8_t)(m->smooth_y / cfg->out_div);

    m->smooth_x = (int16_t)(m->smooth_x - report->x * cfg->out_div);
    m->smooth_y = (int16_t)(m->smooth_y - report->y * cfg->out_div);
    m->pending_report = false;
}

void
ps2mouse_config(const struct ps2mouse *m, struct ps2mouse_config *cfg)
{
    if (!cfg)
        return;
    const struct smooth_cfg *smooth_cfg =
        &g_smooth_cfgs[m ? m->smooth_level : 0];

    cfg->smooth_level = m ? m->smooth_level : 0;
    cfg->deadzone = smooth_cfg->deadzone;
    cfg->keep = smooth_cfg->keep;
    cfg->out_div = smooth_cfg->out_div;
}
