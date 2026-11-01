/* Run against each board's real actions implementation with USB snapshots. */
#include "actions.h"
#include "error.h"
#include "usb.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

uint8_t keyboard_modifier_keys;
uint8_t keyboard_keys[6];
volatile uint8_t keyboard_leds;
struct trackpoint g_trackpoint;

static unsigned keyboard_reports;
static unsigned mouse_reports;
static bool checking_release;
static bool fail_usb;

int8_t
usb_keyboard_send(void)
{
    ++keyboard_reports;
    if (checking_release) {
        assert(keyboard_modifier_keys == 0);
        for (unsigned i = 0; i < sizeof(keyboard_keys); ++i)
            assert(keyboard_keys[i] == 0);
    }
    return fail_usb ? -1 : 0;
}

uint8_t
usb_mouse(uint8_t buttons, int8_t x, int8_t y, bool scroll)
{
    ++mouse_reports;
    if (checking_release)
        assert(buttons == 0 && x == 0 && y == 0 && !scroll);
    return fail_usb ? 1 : 0;
}

void print_firmware_config(void) {}
void reset_mouse_transport(void) {}
void trackpoint_reset(struct trackpoint *m) { memset(m, 0, sizeof(*m)); }
void trackpoint_scroll(struct trackpoint *m, bool enabled)
{
    m->scrolling = enabled;
}

int
main(void)
{
    struct intent in;
    kbdx_error_reset();
    intent_set_mod(&in, true, MOD_SHIFT);
    assert(apply_intent(NULL, &in));
    assert(!apply_intent(NULL, &in)); /* Two physical sources hold Shift. */
    intent_set_key(&in, true, KEY_A);
    assert(apply_intent(NULL, &in));
    action_arg button = {.u8 = {1, 0}};
    action_mouse_button(NULL, true, button);
    assert(keyboard_keys[0] == KEY_A);
    assert(keyboard_modifier_keys == MOD_SHIFT);
    assert(action_mouse_buttons_current() == 1);

    unsigned previous_keyboard = keyboard_reports;
    unsigned previous_mouse = mouse_reports;
    checking_release = true;
    action_release_all();
    checking_release = false;
    assert(keyboard_reports == previous_keyboard + 1);
    assert(mouse_reports == previous_mouse + 1);
    assert(action_mouse_buttons_current() == 0);

    /* Clear the reference counts too, not just the current USB bits. */
    intent_set_mod(&in, true, MOD_SHIFT);
    assert(apply_intent(NULL, &in));
    intent_set_mod(&in, false, MOD_SHIFT);
    assert(apply_intent(NULL, &in));
    assert(keyboard_modifier_keys == 0);

    fail_usb = true;
    checking_release = true;
    action_release_all();
    assert(kbdx_error_count(KBDX_ERROR_USB_SEND) == 2);
    puts("OK: fatal release clears keys, modifiers, mouse buttons and counts");
    return 0;
}
