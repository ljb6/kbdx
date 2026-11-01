#include "twi.h"
#include "error.h"
#include "now.h"

#include <avr/io.h>
#include <stdbool.h>
#include <util/twi.h>

/* These flags are the only mode bits this driver toggles between transfers:
 * START requests bus ownership, TWEA selects ACK-on-read, and the plain
 * transfer case advances whatever byte is already staged in TWDR. */
enum twi_phase {
    TWI_PHASE_START = _BV(TWSTA),
    TWI_PHASE_RECV_ACK = _BV(TWEA),
    TWI_PHASE_RECV_NACK = 0,
    TWI_PHASE_XFER = 0,
};

static inline void
twi_issue(uint8_t extra_bits)
{
    /* Writing TWINT kicks the controller to execute the next bus action. */
    TWCR = (uint8_t)(_BV(TWINT) | _BV(TWEN) | extra_bits);
}

static uint8_t
twi_wait_status(void)
{
    /* This driver is intentionally synchronous: every public operation waits
     * until the controller reports completion and then inspects TW_STATUS. */
    uint16_t started = millis();
    while ((TWCR & _BV(TWINT)) == 0) {
        if ((uint16_t)(millis() - started) >= 10) {
            kbdx_error_record(KBDX_ERROR_TWI_TIMEOUT);
            return 0xFFu;
        }
    }
    return TW_STATUS;
}

static bool
twi_status_is_start(uint8_t status)
{
    /* Repeated starts are valid for register reads, so treat them the same as
     * an initial start. */
    return status == TW_START || status == TW_REP_START;
}

static bool
twi_status_is_write_ack(uint8_t status)
{
    /* The same helper is used for address and data writes. For the read path,
     * sending SLA+R also completes via the write side of the controller. */
    return status == TW_MT_SLA_ACK || status == TW_MT_DATA_ACK ||
           status == TW_MR_SLA_ACK;
}

static uint8_t
twi_push(uint8_t byte)
{
    /* Stage one byte into TWDR and expect the target to ACK it. */
    TWDR = byte;
    twi_issue(TWI_PHASE_XFER);
    {
        uint8_t status = twi_wait_status();
        return twi_status_is_write_ack(status) ? 0 : status;
    }
}

static uint8_t
twi_pull(uint8_t phase, uint8_t expected_status, uint8_t *out)
{
    /* Reads differ only in whether the controller replies with ACK or NACK
     * after receiving the byte, so the expected terminal state is passed in. */
    twi_issue(phase);
    {
        uint8_t status = twi_wait_status();
        if (out)
            *out = TWDR;
        return status == expected_status ? 0 : status;
    }
}

static uint8_t
twi_begin_write(uint8_t addr7)
{
    /* Common start sequence for register writes and write-then-read cycles:
     * START, then the 7-bit address with the write bit cleared. */
    uint8_t rc = twi_start();
    if (rc)
        return rc;
    return twi_write((uint8_t)(addr7 << 1));
}

static uint8_t
twi_begin_read(uint8_t addr7)
{
    /* Register reads begin with a repeated start and the same address with the
     * read bit set. */
    uint8_t rc = twi_start();
    if (rc)
        return rc;
    return twi_write((uint8_t)((addr7 << 1) | 1u));
}

void
twi_init(void)
{
    /* Use a prescaler of 1 and program TWBR from the requested bus frequency.
     * The firmware only uses standard AVR master mode on one bus. */
    TWSR &= (uint8_t)~(_BV(TWPS1) | _BV(TWPS0));
    TWBR = (uint8_t)(((F_CPU / TWI_FREQ) - 16UL) / 2UL);
}

uint8_t
twi_start(void)
{
    /* Claim the bus or issue a repeated start if a transaction is already in
     * progress. Errors are reported as raw AVR TWI status codes. */
    twi_issue(TWI_PHASE_START);
    {
        uint8_t status = twi_wait_status();
        return twi_status_is_start(status) ? 0 : status;
    }
}

uint8_t
twi_write(uint8_t data)
{
    /* Public single-byte write primitive used both directly and by the
     * register helpers below. */
    return twi_push(data);
}

uint8_t
twi_read_ack(uint8_t *data)
{
    /* ACK requests another byte from the target, so callers use this for all
     * but the final byte of a multi-byte read. */
    return twi_pull(TWI_PHASE_RECV_ACK, TW_MR_DATA_ACK, data);
}

uint8_t
twi_read_nack(uint8_t *data)
{
    /* NACK terminates the read cleanly after the current byte. */
    return twi_pull(TWI_PHASE_RECV_NACK, TW_MR_DATA_NACK, data);
}

void
twi_stop(void)
{
    /* STOP is fire-and-wait here so callers can treat transaction lifetime as
     * fully synchronous and immediately begin a fresh transfer afterwards. */
    TWCR = _BV(TWINT) | _BV(TWEN) | _BV(TWSTO);
    uint16_t started = millis();
    while ((TWCR & _BV(TWSTO)) != 0) {
        if ((uint16_t)(millis() - started) >= 10) {
            TWCR = 0;
            kbdx_error_record(KBDX_ERROR_TWI_TIMEOUT);
            return;
        }
    }
}

uint8_t
twi_write_regs(uint8_t addr7, uint8_t reg, const uint8_t *data, uint8_t len)
{
    /* Convenience helper for register-mapped devices that accept one register
     * address followed by a short data payload in the same write transaction. */
    uint8_t rc = twi_begin_write(addr7);
    if (rc)
        goto done;

    rc = twi_push(reg);
    if (rc)
        goto done;

    for (uint8_t i = 0; i < len; ++i) {
        rc = twi_push(data[i]);
        if (rc)
            goto done;
    }

done:
    twi_stop();
    return rc;
}

uint8_t
twi_write_reg8(uint8_t addr7, uint8_t reg, uint8_t value)
{
    /* Common single-byte specialization used by GPIO expanders and sensors. */
    return twi_write_regs(addr7, reg, &value, 1);
}

uint8_t
twi_read_reg8(uint8_t addr7, uint8_t reg, uint8_t *value)
{
    /* Standard register read transaction:
     *   START + SLA+W, register index, repeated START + SLA+R, final byte. */
    uint8_t rc = twi_begin_write(addr7);
    if (rc)
        goto done;

    rc = twi_push(reg);
    if (rc)
        goto done;

    rc = twi_begin_read(addr7);
    if (rc)
        goto done;

    rc = twi_pull(TWI_PHASE_RECV_NACK, TW_MR_DATA_NACK, value);

done:
    twi_stop();
    return rc;
}
