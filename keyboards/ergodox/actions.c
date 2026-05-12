#include "actions.h"

#include <avr/io.h>
#include "usb.h"

#include <string.h>
#include <util/delay.h>

static uint8_t mouse_buttons_keys;

uint8_t
action_mouse_buttons_current(void)
{
    return (uint8_t)(mouse_buttons_keys & 0x07u);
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
    usb_keyboard_send();

    keyboard_keys[0] = 0;
    usb_keyboard_send();

    keyboard_modifier_keys = saved_mods;
    memcpy(keyboard_keys, saved_keys, sizeof(saved_keys));
    usb_keyboard_send();
}

static void
send_mac_unicode_hex(uint16_t codepoint)
{
    uint8_t saved_mods = keyboard_modifier_keys;
    uint8_t saved_keys[6];
    memcpy(saved_keys, keyboard_keys, sizeof(saved_keys));

    keyboard_modifier_keys = (uint8_t)(saved_mods | MOD_ALT);
    memset(keyboard_keys, 0, sizeof(keyboard_keys));
    usb_keyboard_send();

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
        usb_keyboard_send();
        keyboard_keys[0] = 0;
        usb_keyboard_send();
    }

    keyboard_modifier_keys = saved_mods;
    memcpy(keyboard_keys, saved_keys, sizeof(saved_keys));
    usb_keyboard_send();
}

static void
enter_bootloader(void)
{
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
    usb_mouse(action_mouse_buttons_current(), 0, 0, 0);
}

void
action_mouse_more_smooth(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    ps2mouse_smooth(&g_ps2mouse, 1);
}

void
action_mouse_less_smooth(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    ps2mouse_smooth(&g_ps2mouse, -1);
}

void
action_mouse_reset(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)arg;
    if (!press)
        return;
    ps2mouse_reset(&g_ps2mouse);
    reset_mouse_transport();
    usb_mouse(action_mouse_buttons_current(), 0, 0, 0);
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
    bool press = in->press;
    bool changed = false;

    /* WASD-to-mouse hack: pressing WASD nudges the mouse while still acting as
     * keys. */
    if (press && in->kind == INTENT_KIND_KEY) {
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
            usb_mouse(action_mouse_buttons_current(), dx, dy, 0);
        }
    }

    if (in->kind == INTENT_KIND_MOD) {
        uint8_t m = in->v.mods;
        if (press) {
            uint8_t next = (uint8_t)(keyboard_modifier_keys | m);
            changed = next != keyboard_modifier_keys;
            keyboard_modifier_keys = next;
        } else {
            uint8_t next = (uint8_t)(keyboard_modifier_keys & (uint8_t)~m);
            changed = next != keyboard_modifier_keys;
            keyboard_modifier_keys = next;
        }
        return changed;
    }
    if (in->kind == INTENT_KIND_KEY) {
        uint8_t key = in->v.keycode;
        if (press) {
            for (uint8_t i = 0; i < 6; ++i) {
                if (keyboard_keys[i] == key)
                    return changed;
            }
            for (uint8_t i = 0; i < 6; ++i) {
                if (keyboard_keys[i] == 0) {
                    keyboard_keys[i] = key;
                    changed = true;
                    break;
                }
            }
        } else {
            for (uint8_t i = 0; i < 6; ++i) {
                if (keyboard_keys[i] == key) {
                    keyboard_keys[i] = 0;
                    changed = true;
                }
            }
        }
        return changed;
    }
    if (in->kind == INTENT_KIND_ACTION && in->v.action.fn) {
        in->v.action.fn(bnd, press, in->v.action.arg);
    }
    return changed;
}
