#include "error.h"

#include <assert.h>
#include <setjmp.h>
#include <stdio.h>

static jmp_buf halted;
static unsigned reports;
static unsigned releases;
static unsigned stage;
static enum kbdx_error last_error;
static uint8_t last_count;

void
kbdx_error_report(enum kbdx_error error, uint8_t count)
{
    if (kbdx_error_is_fatal(error)) {
        assert(stage == 1);
        stage = 2;
    }
    ++reports;
    last_error = error;
    last_count = count;
}

void
kbdx_error_release_outputs(void)
{
    assert(stage == 0);
    stage = 1;
    ++releases;
}

_Noreturn void
kbdx_error_halt(void)
{
    assert(stage == 2);
    longjmp(halted, 1);
}

static void
reset(void)
{
    kbdx_error_reset();
    reports = releases = stage = 0;
}

int
main(void)
{
    reset();
    kbdx_error_record(KBDX_ERROR_PS2_PACKET);
    assert(kbdx_error_count(KBDX_ERROR_PS2_PACKET) == 1);
    assert(reports == 0 && releases == 0);
    kbdx_error_service();
    assert(reports == 1 && releases == 0);
    assert(last_error == KBDX_ERROR_PS2_PACKET && last_count == 1);
    kbdx_error_service();
    assert(reports == 1);

    reset();
    for (unsigned i = 0; i < 300; ++i) {
        kbdx_error_record(KBDX_ERROR_PS2_TRANSPORT);
        kbdx_error_service();
    }
    assert(kbdx_error_count(KBDX_ERROR_PS2_TRANSPORT) == UINT8_MAX);
    assert(reports == 8); /* 1, 2, 4, 8, 16, 32, 64, 128 */
    assert(last_count == 128 && releases == 0);

    reset();
    kbdx_error_record(KBDX_ERROR_PS2_PACKET);
    kbdx_error_record(KBDX_ERROR_INTENT_OVERFLOW);
    assert(reports == 0 && releases == 0); /* Still in analysis phase. */
    if (setjmp(halted) == 0) {
        kbdx_error_service();
        assert(!"fatal service returned without halting");
    }
    assert(releases == 1 && reports == 1 && stage == 2);
    assert(last_error == KBDX_ERROR_INTENT_OVERFLOW && last_count == 1);

    reset();
    kbdx_error_record(KBDX_ERROR_COUNT);
    kbdx_error_record((enum kbdx_error)-1);
    kbdx_error_service();
    assert(reports == 0);
    assert(kbdx_error_count(KBDX_ERROR_COUNT) == 0);
    assert(!kbdx_error_is_fatal(KBDX_ERROR_COUNT));
    puts("OK: deferred errors, counters, fatal priority and release-before-halt");
    return 0;
}
