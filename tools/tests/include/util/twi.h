#pragma once
#include <avr/io.h>
#define TW_STATUS (TWSR & 0xf8u)
enum { TW_START=0x08, TW_REP_START=0x10, TW_MT_SLA_ACK=0x18,
       TW_MT_DATA_ACK=0x28, TW_MR_SLA_ACK=0x40, TW_MR_DATA_ACK=0x50,
       TW_MR_DATA_NACK=0x58 };
