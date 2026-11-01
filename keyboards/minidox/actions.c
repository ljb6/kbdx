#include "actions.h"

#include "usb.h"
#include "error.h"

#include <avr/io.h>
#include <string.h>
#include <util/delay.h>

#ifdef DEBUG_KEYS
#include <stdio.h>
#endif

static uint8_t mouse_buttons_keys;
static uint8_t modifier_counts[8];

#define TRACKED_MODIFIERS                                                     \
    (uint8_t)(MOD_CTRL | MOD_SHIFT | MOD_ALT | MOD_SUPER | MOD_RALT)

uint8_t
action_mouse_buttons_current(void)
{
    return (uint8_t)(mouse_buttons_keys & 0x07u);
}

static void
send_keyboard_report(void)
{
    if (usb_keyboard_send() != 0)
        kbdx_error_record(KBDX_ERROR_USB_SEND);
}

void
action_mouse_send(int8_t dx, int8_t dy, bool scroll)
{
    if (usb_mouse(action_mouse_buttons_current(), dx, dy, scroll) != 0)
        kbdx_error_record(KBDX_ERROR_USB_SEND);
}

void
action_release_all(void)
{
    mouse_buttons_keys = 0;
    memset(modifier_counts, 0, sizeof(modifier_counts));
    keyboard_modifier_keys = 0;
    memset(keyboard_keys, 0, sizeof(keyboard_keys));
    send_keyboard_report();
    action_mouse_send(0, 0, false);
}

static void
send_tap_with_mods(uint8_t mods, uint8_t key)
{
    uint8_t saved_mods = keyboard_modifier_keys;
    uint8_t saved_keys[6];
    memcpy(saved_keys, keyboard_keys, sizeof(saved_keys));

    keyboard_modifier_keys = (uint8_t)(saved_mods | mods);
    memset(keyboard_keys, 0, sizeof(keyboard_keys));
    keyboard_keys[0] = key;
    send_keyboard_report();

    keyboard_keys[0] = 0;
    send_keyboard_report();

    keyboard_modifier_keys = saved_mods;
    memcpy(keyboard_keys, saved_keys, sizeof(saved_keys));
    send_keyboard_report();
}

void
action_shifted_key(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    if (press)
        send_tap_with_mods(MOD_SHIFT, arg.u8[0]);
}

static uint8_t
active_modifier_bits(void)
{
    uint8_t mods = 0;
    for (uint8_t bit = 0; bit < 8; ++bit) {
        if (modifier_counts[bit])
            mods |= (uint8_t)(1u << bit);
    }
    return (uint8_t)(mods & TRACKED_MODIFIERS);
}

static bool
apply_modifier_intent(bool down, uint8_t mods)
{
    uint8_t old_mods = keyboard_modifier_keys;
    mods &= TRACKED_MODIFIERS;

    for (uint8_t bit = 0; bit < 8; ++bit) {
        uint8_t mask = (uint8_t)(1u << bit);
        if ((mods & mask) == 0)
            continue;
        if (down) {
            if (modifier_counts[bit] != UINT8_MAX)
                ++modifier_counts[bit];
        } else if (modifier_counts[bit] > 0) {
            --modifier_counts[bit];
        }
    }

    keyboard_modifier_keys = (uint8_t)((old_mods & ~TRACKED_MODIFIERS) |
                                       active_modifier_bits());
    return keyboard_modifier_keys != old_mods;
}

static void
send_mac_unicode_hex(uint16_t codepoint)
{
    uint8_t saved_mods = keyboard_modifier_keys;
    uint8_t saved_keys[6];
    memcpy(saved_keys, keyboard_keys, sizeof(saved_keys));

    keyboard_modifier_keys = (uint8_t)(saved_mods | MOD_ALT);
    memset(keyboard_keys, 0, sizeof(keyboard_keys));
    send_keyboard_report();

    for (int shift = 12; shift >= 0; shift -= 4) {
        uint8_t nib = (uint8_t)((codepoint >> shift) & 0x0Fu);
        uint8_t key = 0;
        switch (nib) {
            case 0:
                key = KEY_0;
                break;
            case 1:
                key = KEY_1;
                break;
            case 2:
                key = KEY_2;
                break;
            case 3:
                key = KEY_3;
                break;
            case 4:
                key = KEY_4;
                break;
            case 5:
                key = KEY_5;
                break;
            case 6:
                key = KEY_6;
                break;
            case 7:
                key = KEY_7;
                break;
            case 8:
                key = KEY_8;
                break;
            case 9:
                key = KEY_9;
                break;
            case 10:
                key = KEY_A;
                break;
            case 11:
                key = KEY_B;
                break;
            case 12:
                key = KEY_C;
                break;
            case 13:
                key = KEY_D;
                break;
            case 14:
                key = KEY_E;
                break;
            default:
                key = KEY_F;
                break;
        }
        keyboard_keys[0] = key;
        send_keyboard_report();
        keyboard_keys[0] = 0;
        send_keyboard_report();
    }

    keyboard_modifier_keys = saved_mods;
    memcpy(keyboard_keys, saved_keys, sizeof(saved_keys));
    send_keyboard_report();
}

static void
enter_bootloader(void)
{
#ifdef __AVR__
    UDCON  = 1;
    USBCON = (1 << FRZCLK);
    UCSR1B = 0;
    _delay_ms(5);
    EIMSK  = 0;
    PCICR  = 0;
    SPCR   = 0;
    ACSR   = 0;
    EECR   = 0;
    ADCSRA = 0;
    TIMSK0 = 0;
    TIMSK1 = 0;
    TIMSK3 = 0;
    TIMSK4 = 0;
    UCSR1B = 0;
    TWCR   = 0;
    DDRB   = 0;
    DDRC   = 0;
    DDRD   = 0;
    DDRE   = 0;
    DDRF   = 0;
    TWCR   = 0;
    PORTB  = 0;
    PORTC  = 0;
    PORTD  = 0;
    PORTE  = 0;
    PORTF  = 0;

    *((volatile uint16_t *)0x0800u) = 0x7777u;
    asm volatile("jmp 0x7E00");
#endif
}

void
action_mouse_button(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    uint8_t mask = (uint8_t)(arg.u8[0] & 0x07u);
    if (press) {
        mouse_buttons_keys |= mask;
    } else {
        mouse_buttons_keys &= (uint8_t)~mask;
    }
    action_mouse_send(0, 0, false);
}

void
action_mouse_scroll(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    trackpoint_scroll(&g_trackpoint, press);
    action_mouse_send(0, 0, true);
}

void
action_mouse_reset(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    trackpoint_reset(&g_trackpoint);
    reset_mouse_transport();
    action_mouse_send(0, 0, 0);
}

void
action_mouse_move(struct binder *bnd, bool press, action_arg arg)
{
    int8_t dx = 0;
    int8_t dy = 0;

    (void)bnd;
    if (!press)
        return;
    switch (arg.u8[0]) {
        case 0:
            dx = -5;
            break;
        case 1:
            dy = -5;
            break;
        case 2:
            dx = 5;
            break;
        default:
            return;
    }
    action_mouse_send(dx, dy, false);
}

void
action_print_config(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    print_firmware_config();
}

void
action_input_source_next(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    /* macOS default: next input source = Ctrl+Space */
    send_tap_with_mods(MOD_CTRL, KEY_SPACE);
}

void
action_input_source_prev(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    /* macOS default: previous input source = Ctrl+Alt+Space */
    if (!press)
        return;
    send_tap_with_mods((uint8_t)(MOD_CTRL | MOD_ALT), KEY_SPACE);
}

void
action_mac_unicode_hex(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    if (!press)
        return;
    send_mac_unicode_hex(arg.u16);
}

void
action_bootloader(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    enter_bootloader();
}

bool
apply_intent(struct binder *bnd, const struct intent *in)
{
    if (!in)
        return false;
    bool down    = in->down;
    bool changed = false;

    /* WASD-to-mouse hack: pressing WASD nudges the mouse while still acting as
     * keys. */
    if (down && in->kind == INTENT_KIND_KEY) {
        int8_t dx = 0, dy = 0;
        switch (in->v.keycode) {
            case KEY_W:
                dy = -5;
                break;
            case KEY_S:
                dy = 5;
                break;
            case KEY_A:
                dx = -5;
                break;
            case KEY_D:
                dx = 5;
                break;
            default:
                break;
        }
        if (dx || dy) {
            action_mouse_send(dx, dy, 0);
        }
    }

    if (in->kind == INTENT_KIND_MOD) {
        return apply_modifier_intent(down, in->v.mods);
    }
    if (in->kind == INTENT_KIND_KEY) {
        uint8_t key = in->v.keycode;
        if (down) {
            for (uint8_t i = 0; i < 6; ++i) {
                if (keyboard_keys[i] == key)
                    return changed;
            }
            for (uint8_t i = 0; i < 6; ++i) {
                if (keyboard_keys[i] == 0) {
                    keyboard_keys[i] = key;
                    changed          = true;
                    break;
                }
            }
        } else {
            for (uint8_t i = 0; i < 6; ++i) {
                if (keyboard_keys[i] == key) {
                    keyboard_keys[i] = 0;
                    changed          = true;
                }
            }
        }
        return changed;
    }
    if (in->kind == INTENT_KIND_ACTION && in->v.action.fn) {
        in->v.action.fn(bnd, down, in->v.action.arg);
    }
    return changed;
}

void
apply_intents(struct binder *bnd, intent_rbuf *intents)
{
    bool keyboard_dirty  = false;
    uint8_t pending_keys[6] = {0};
    uint8_t pending_mods    = 0;

    while (!intent_rbuf_empty(intents)) {
        struct intent in;
        if (!intent_rbuf_pop(intents, &in))
            break;
#ifdef DEBUG_KEYS
        if (in.kind == INTENT_KIND_KEY) {
            printf("key %s %u\r\n", in.down ? "down" : "up", in.v.keycode);
        }
#endif
        if (keyboard_dirty) {
            bool flush = false;
            if (in.kind == INTENT_KIND_KEY && !in.down) {
                for (uint8_t i = 0; i < 6; ++i)
                    flush = flush || pending_keys[i] == in.v.keycode;
            } else if (in.kind == INTENT_KIND_MOD && !in.down) {
                flush = (pending_mods & in.v.mods) != 0;
            }
            if (flush) {
                send_keyboard_report();
                keyboard_dirty = false;
                memset(pending_keys, 0, sizeof(pending_keys));
                pending_mods = 0;
            }
        }
        if (apply_intent(bnd, &in)) {
            keyboard_dirty = true;
            if (in.kind == INTENT_KIND_KEY && in.down) {
                for (uint8_t i = 0; i < 6; ++i) {
                    if (pending_keys[i] == 0) {
                        pending_keys[i] = in.v.keycode;
                        break;
                    }
                }
            } else if (in.kind == INTENT_KIND_MOD && in.down) {
                pending_mods |= in.v.mods;
            }
        }
    }
    if (keyboard_dirty)
        send_keyboard_report();
}
