/* Control port library. The ports are read by the SMPC, which raises an interrupt when it has data. */
#ifndef LIB_SEGA_PAD_H
#define LIB_SEGA_PAD_H

#include "types.h"

/* SMPC registers. The responses are read in pad_ports.c. */
#define SMPC_ARGUMENT(N) (*(volatile u8 *)(0x20100001 + (N) * 2))
#define SMPC_COMMAND (*(volatile u8 *)0x2010001F)
#define SMPC_STATUS (*(volatile u8 *)0x20100061)
#define SMPC_BUSY (*(volatile u8 *)0x20100063)

/* Modes of pad_ports_init */
enum {
    PORTS_READ_STATUS, /* only the console status, which is stored but never used */
    PORTS_READ_PADS,
    PORTS_READ_CLOCK_AND_PADS
};

/* Record layouts. Their names come from the peripheral id that the SMPC reports for each device. PORT_RAW stores the
   response bytes as they are. */
enum {
    PORT_PAD = 0x00,
    PORT_ANALOG = 0x10,
    PORT_MOUSE = 0x20,
    PORT_KEYBOARD = 0x30,
    PORT_MEGA_DRIVE_3_BUTTONS = 0xE1,
    PORT_MEGA_DRIVE_6_BUTTONS = 0xE2,
    PORT_RAW = 0xFF
};

/* Points just past the last clock response, 7 bytes that start with the seconds at -7. Minutes, hours and day follow,
   then a byte with the weekday in the high half and the month in the low half, then two bytes of year. All but the
   weekday and month byte are BCD. pad_ports.c explains the odd base. */
extern u8 *clock_answer_ready;

/* lib/sega_pad/pad_ports.c */
s32 pad_ports_init(u8 mode, u16 ports, u8 type, u8 size, u8 *buf, u8 skip);

#endif
