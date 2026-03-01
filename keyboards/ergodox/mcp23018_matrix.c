#include "mcp23018_matrix.h"
#include "twi.h"

#include <stdint.h>

#define MCP23018_TWI_ADDRESS 0b0100000

#define IODIRA 0x00
#define IOCON 0x0A
#define GPPUA 0x0C
#define GPIOA 0x12
#define GPIOB 0x13
#define OLATA 0x14

uint8_t
mcp23018_matrix_init(void)
{
    static const uint8_t iocon[] = {0x00, 0x00};
    static const uint8_t iodir[] = {0b10000000, 0b11111111};
    static const uint8_t gppu[]  = {0b10000000, 0b11111111};
    static const uint8_t olat[]  = {0xFF, 0xFF};
    uint8_t rc = twi_write_regs(MCP23018_TWI_ADDRESS, IOCON, iocon,
                                (uint8_t)sizeof(iocon));
    if (rc)
        return rc;
    rc = twi_write_regs(MCP23018_TWI_ADDRESS, IODIRA, iodir,
                                (uint8_t)sizeof(iodir));
    if (rc)
        return rc;
    rc = twi_write_regs(MCP23018_TWI_ADDRESS, GPPUA, gppu,
                        (uint8_t)sizeof(gppu));
    if (rc)
        return rc;
    return twi_write_regs(MCP23018_TWI_ADDRESS, OLATA, olat,
                          (uint8_t)sizeof(olat));
}

uint8_t
mcp23018_matrix_release_columns(void)
{
    return twi_write_reg8(MCP23018_TWI_ADDRESS, GPIOA, 0xFF);
}

uint8_t
mcp23018_matrix_read_column(uint8_t col, uint8_t *rows)
{
    uint8_t rc;
    if (col >= 7 || !rows)
        return 0xFFu;

    rc = twi_start();
    if (rc)
        goto out;
    rc = twi_write((uint8_t)(MCP23018_TWI_ADDRESS << 1));
    if (rc)
        goto out;
    rc = twi_write(GPIOA);
    if (rc)
        goto out;
    rc = twi_write((uint8_t)(0xFFu & ~(1u << col)));
    if (rc)
        goto out;
    rc = twi_start();
    if (rc)
        goto out;
    rc = twi_write((uint8_t)((MCP23018_TWI_ADDRESS << 1) | 1u));
    if (rc)
        goto out;
    rc = twi_read_nack(rows);

out:
    twi_stop();
    return rc;
}
