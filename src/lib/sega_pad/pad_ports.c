/* Reads the control ports with the SMPC's INTBACK command and unpacks one record per device.

   pad_ports_init sends the command, and pad_ports_interrupt picks up the response. A long response comes in several
   blocks of 32 bytes with an interrupt for each. The library is built for a loop in which pad_ports_collect returns the
   finished records and sends the next command. The game and the movie player never call it, and call pad_ports_init
   again at the end of every vblank instead.

   "Port" means one device here. A multiplayer adapter puts several of them on one of the two sockets. */
#include "common.h"
#include "lib/bios.h"
#include "lib/sega_pad.h"

/* The rest of the SMPC. All registers are at odd addresses. */
#define SMPC_ANSWER(N) ((volatile u8 *)(0x20100021 + (N) * 2))
#define SMPC_DIRECTION_1 (*(volatile u8 *)0x20100079) /* direct access without the SMPC (always off here) */
#define SMPC_DIRECTION_2 (*(volatile u8 *)0x2010007B)
#define SMPC_DIRECT_MODE (*(volatile u8 *)0x2010007D)
#define SMPC_LATCH_ENABLE (*(volatile u8 *)0x2010007F)

#define SMPC_INTBACK 0x10 /* command: read status and ports */

/* SMPC_STATUS */
#define STATUS_RESET_BUTTON 0x10
#define STATUS_MORE_TO_COME 0x20

/* First two arguments of INTBACK */
#define ASK_STATUS 1
#define ASK_PORTS 8
#define ASK_15_BYTES 0 /* per device in both sockets */
#define ASK_255_BYTES 0x50

#define SMPC_INTERRUPT 71
#define SMPC_INTERRUPT_MASK 0x80

#define NOT_CONNECTED 0xFF /* device type */

#define CLOCK_BYTES 7 /* format at clock_answer_ready in sega_pad.h */

/* pad_reading_state */
enum {
    READING,
    READING_DONE, /* all ports have a record */
    READING_WAITS /* for the next block */
};

/* Records. Buttons are active low. A bit of new_presses is 0 only in the first reading with that button held. */
typedef struct {
    u16 buttons;
    u16 new_presses;
    u8 device_type;
    u8 unused;
} PadRecord;

typedef struct {
    u16 buttons;
    s16 x;
    s16 y;
    s16 z;
    u16 new_presses;
    s16 x_change;
    s16 y_change;
    s16 z_change;
    u8 device_type;
    u8 unused;
} AnalogRecord;

typedef struct {
    u16 buttons;  /* as on a pad (see pad_port_make_record) */
    u16 flags;    /* inverted (see MOUSE_LEFT) */
    s16 x;
    s16 y;
    u16 new_presses;
    u16 unk_A[3]; /* cleared (otherwise unused) */
    u8 device_type;
    u8 unused;
} MouseRecord;

typedef struct {
    u16 buttons;  /* the keys that emulate a pad */
    u8 key_flags; /* inverted */
    u8 key_code;
    u16 new_presses;
    u8 unk_6;
    u8 unk_7;
    u8 device_type;
    u8 unused;
} KeyboardRecord;

typedef struct {
    u8 buttons;
    u8 new_presses;
    u8 device_type;
} ByteRecord;

/* Current port in the set being filled and in the previous set */
#define NOW(TYPE) (((TYPE *)pad_records_filling)[pad_port_index])
#define BEFORE(TYPE) (((TYPE *)pad_records_before)[pad_port_index])

/* The device type and then the bytes of the response */
#define RAW_RECORD (pad_records_filling + pad_port_index * (pad_bytes_per_answer + 1))

/* Third byte of a mouse response (behind the two bytes of an emulated pad) */
#define MOUSE_LEFT 1
#define MOUSE_RIGHT 2
#define MOUSE_MIDDLE 4
#define MOUSE_START 8
#define MOUSE_X_NEGATIVE 16
#define MOUSE_Y_NEGATIVE 32
#define MOUSE_X_OVERFLOW 64
#define MOUSE_Y_OVERFLOW 128
#define MOUSE_STILL 10 /* largest movement that is not a direction on the emulated pad */

/* First byte of a pad response (active low) */
#define PAD_BYTE_RIGHT 0x80
#define PAD_BYTE_LEFT 0x40
#define PAD_BYTE_DOWN 0x20
#define PAD_BYTE_UP 0x10
#define PAD_BYTE_START 0x08
#define PAD_BYTE_A 0x04
#define PAD_BYTE_C 0x02
#define PAD_BYTE_B 0x01

/* Arguments of pad_ports_init */
extern u8 smpc_command_arguments[3];
extern u8 pad_ports_mode;
extern u16 pad_port_count;
extern u8 pad_record_type;
extern u8 pad_bytes_per_answer; /* also the length of a raw record */
extern u8 pad_calls_to_skip;
extern u8 *pad_records_memory;

/* The caller's buffer: two sets of records and space for one response */
extern u8 *pad_records_filling;
extern u8 *pad_records_before;
extern u8 *pad_answer_room;
extern u8 *pad_swap_pointer;

/* Double buffer for the clock. Since pad_ports_collect never swaps the two, the first is always the one being filled
   and clock_answer_ready always points at the second. The 7 bytes before clock_answer_ready are therefore the current
   time, and the game reads those. */
extern u8 clock_answers[2 * CLOCK_BYTES];
extern u8 *clock_answer_filling;
extern u8 clock_was_read;
extern u8 smpc_status_ready; /* never read */

/* pad_ports_collect */
extern s32 pad_calls_skipped;
extern u8 pad_missing_answer_count; /* consecutive readings with ports missing */
extern u8 reset_button_held;
extern s32 reset_button_calls;

/* Parser state */
extern u8 pad_reading_state;
extern u8 *smpc_answer_cursor;
extern u8 smpc_continue_bits; /* toggling a bit requests the next block */
extern s32 pad_socket_index;
extern s32 pad_devices_left;  /* in this socket */
extern s32 pad_port_index;

/* What the next byte is */
extern u8 pad_at_type;
extern u8 pad_at_long_size;   /* extra size byte of a response above 15 bytes */
extern u8 pad_at_answer;
extern u8 pad_answer_goes_on; /* in the next block */
extern u8 pad_answer_complete;
extern u8 pad_has_surplus;    /* bytes beyond pad_bytes_per_answer, to be skipped */

/* The current response. It is parsed in place in the registers, or in memory if it was split over two blocks. */
extern u8 pad_device_type;
extern u8 pad_bytes_per_answer_saved; /* restores pad_bytes_per_answer after a mouse */
extern u8 *pad_answer_start;
extern u8 pad_answer_step;            /* 1 in memory, 2 in the registers */
extern u8 *pad_answer_write_cursor;
extern u8 pad_short_answer[6];

#define ANSWER(N) pad_answer_start[pad_answer_step * (N)]

void pad_ports_interrupt(void);
void pad_ports_reading_reset(void);
s32 smpc_request_ports(void);
void pad_ports_clear_unread(void);
void pad_port_clear_record(void);
void pad_port_clear_answer(void);
void pad_port_set_identity(u8 type);

/* ports is the number of records to keep, type their layout and size the number of bytes to take from each device, 2
   for a pad. buf needs room for two sets of records and one response. skip is the number of pad_ports_collect calls
   between two readings.

   Returns 1 if the SMPC was busy and the command was not sent. */
s32 pad_ports_init(u8 mode, u16 ports, u8 type, u8 size, u8 *buf, u8 skip) {
    SMPC_DIRECTION_1 = 0;
    SMPC_DIRECTION_2 = 0;
    SMPC_LATCH_ENABLE = 0;
    SMPC_DIRECT_MODE = 0;
    SYS_SETUINT(SMPC_INTERRUPT, pad_ports_interrupt);
    SYS_CHGSCUIM(~SMPC_INTERRUPT_MASK, 0);

    pad_ports_mode = mode;
    switch (mode) {
    case PORTS_READ_STATUS:
        smpc_command_arguments[0] = ASK_STATUS;
        smpc_command_arguments[1] = 0;
        smpc_status_ready = 0;
        return smpc_request_ports();
    case PORTS_READ_PADS:
        smpc_command_arguments[0] = 0;
        smpc_command_arguments[1] = ASK_PORTS;
        break;
    case PORTS_READ_CLOCK_AND_PADS:
        smpc_command_arguments[0] = ASK_STATUS;
        smpc_command_arguments[1] = ASK_PORTS;
        clock_was_read = 0;
        break;
    }

    pad_bytes_per_answer = size;
    pad_port_count = ports;
    pad_calls_to_skip = skip;
    pad_record_type = type;
    pad_records_memory = buf;
    pad_calls_skipped = 0;
    if (size <= 15)
        smpc_command_arguments[1] |= ASK_15_BYTES;
    else
        smpc_command_arguments[1] |= ASK_255_BYTES;

    clock_answer_filling = clock_answers;
    clock_answer_ready = clock_answers + CLOCK_BYTES;
    pad_records_before = pad_records_memory;
    switch (pad_record_type) {
    case PORT_RAW:
        pad_records_filling = pad_records_memory + pad_port_count * (pad_bytes_per_answer + 1);
        pad_answer_room = pad_records_memory + pad_port_count * (pad_bytes_per_answer + 1) * 2;
        break;
    case PORT_ANALOG:
        pad_records_filling = pad_records_memory + pad_port_count * sizeof(AnalogRecord);
        pad_answer_room = pad_records_memory + pad_port_count * (2 * sizeof(AnalogRecord));
        break;
    case PORT_MOUSE:
        pad_records_filling = pad_records_memory + pad_port_count * sizeof(MouseRecord);
        pad_answer_room = pad_records_memory + pad_port_count * (2 * sizeof(MouseRecord));
        break;
    case PORT_KEYBOARD:
        pad_records_filling = pad_records_memory + pad_port_count * sizeof(KeyboardRecord);
        pad_answer_room = pad_records_memory + pad_port_count * (2 * sizeof(KeyboardRecord));
        break;
    case PORT_MEGA_DRIVE_3_BUTTONS:
        pad_records_filling = pad_records_memory + pad_port_count * sizeof(ByteRecord);
        pad_answer_room = pad_records_memory + pad_port_count * (2 * sizeof(ByteRecord));
        break;
    case PORT_PAD:
    case PORT_MEGA_DRIVE_6_BUTTONS:
        pad_records_filling = pad_records_memory + pad_port_count * sizeof(PadRecord);
        pad_answer_room = pad_records_memory + pad_port_count * (2 * sizeof(PadRecord));
        break;
    }

    pad_port_index = 0;
    pad_ports_clear_unread();
    pad_swap_pointer = pad_records_filling;
    pad_records_filling = pad_records_before;
    pad_records_before = pad_swap_pointer;
    pad_port_index = 0;
    pad_ports_clear_unread();
    pad_ports_reading_reset();
    return smpc_request_ports();
}

/* *out gets the latest set of records. A port that does not respond keeps its old record for two readings and is
   cleared in the third. The reset button has to be held for three calls.

   Returns 0 if this call was skipped, otherwise the result of smpc_request_ports. Never called. */
s32 pad_ports_collect(u8 **out) {
    if (pad_ports_mode != PORTS_READ_PADS && pad_ports_mode != PORTS_READ_CLOCK_AND_PADS) {
        *out = 0;
        return 1;
    }

    if (SMPC_STATUS & STATUS_RESET_BUTTON) {
        if (++reset_button_calls > 2) {
            reset_button_held = 1;
            reset_button_calls--;
        }
    } else {
        reset_button_held = 0;
        reset_button_calls = 0;
    }

    if (pad_calls_skipped < pad_calls_to_skip) {
        pad_calls_skipped++;
        return 0;
    }
    pad_calls_skipped = 0;

    if (pad_port_index < pad_port_count) {
        if (++pad_missing_answer_count > 2) {
            pad_ports_clear_unread();
            pad_missing_answer_count--;
        }
    } else
        pad_missing_answer_count = 0;

    pad_swap_pointer = clock_answer_filling;
    clock_answer_filling = clock_answer_ready;
    clock_answer_ready = pad_swap_pointer;
    pad_swap_pointer = pad_records_filling;
    pad_records_filling = pad_records_before;
    pad_records_before = pad_swap_pointer;
    *out = pad_records_before;
    pad_ports_reading_reset();
    return smpc_request_ports();
}

/* Parses the output registers. The first block starts with the clock in PORTS_READ_CLOCK_AND_PADS. For each socket
   there is a byte with the number of devices, then for each device a byte with its type and size and the data. At the
   end of a block it requests the next one or stops the SMPC. With PORTS_READ_STATUS it only stores the console
   status. */
INCLUDE_ASM(PROGRAM, pad_ports_interrupt);

void pad_ports_check_done(void) {
    if (pad_port_index >= pad_port_count)
        pad_reading_state = READING_DONE;
}

void pad_ports_check_more(void) {
    if (smpc_answer_cursor >= SMPC_ANSWER(32) && (SMPC_STATUS & STATUS_MORE_TO_COME))
        pad_reading_state = READING_WAITS;
}

/* A response that continues in the next block is collected in memory. Mouse data is stored with an offset of 2, which
   leaves space for the emulated pad. A caller who asked for four bytes or less may not have provided for that, so
   pad_short_answer is used then. */
void pad_port_gather_answer(u8 *end) {
    pad_port_clear_answer();
    pad_answer_start = pad_answer_room;
    pad_answer_write_cursor = pad_answer_room;
    pad_answer_step = 1;
    if (pad_device_type == PORT_MOUSE) {
        if (pad_bytes_per_answer_saved <= 4) {
            pad_answer_start = pad_short_answer;
            pad_answer_write_cursor = pad_short_answer + 2;
        } else
            pad_answer_write_cursor += 2;
    }
    while (smpc_answer_cursor < end) {
        *pad_answer_write_cursor = *smpc_answer_cursor;
        pad_answer_write_cursor++;
        smpc_answer_cursor += 2;
    }
}

/* A mouse is turned into a pad first: the movement becomes the directions, and the buttons become A, B, C and Start. */
void pad_port_make_record(void) {
    u32 i;

    if (pad_device_type == PORT_MOUSE) {
        ANSWER(0) = 0xFF;
        ANSWER(1) = 0xFF;
        if (ANSWER(2) & MOUSE_Y_OVERFLOW) {
            if (ANSWER(2) & MOUSE_Y_NEGATIVE)
                ANSWER(0) &= (u8)~PAD_BYTE_DOWN;
            else
                ANSWER(0) &= (u8)~PAD_BYTE_UP;
        } else if (ANSWER(4) > MOUSE_STILL) {
            if (ANSWER(2) & MOUSE_Y_NEGATIVE)
                ANSWER(0) &= (u8)~PAD_BYTE_DOWN;
            else
                ANSWER(0) &= (u8)~PAD_BYTE_UP;
        }
        if (ANSWER(2) & MOUSE_X_OVERFLOW) {
            if (ANSWER(2) & MOUSE_X_NEGATIVE)
                ANSWER(0) &= (u8)~PAD_BYTE_LEFT;
            else
                ANSWER(0) &= (u8)~PAD_BYTE_RIGHT;
        } else if (ANSWER(3) > MOUSE_STILL) {
            if (ANSWER(2) & MOUSE_X_NEGATIVE)
                ANSWER(0) &= (u8)~PAD_BYTE_LEFT;
            else
                ANSWER(0) &= (u8)~PAD_BYTE_RIGHT;
        }
        if (ANSWER(2) & MOUSE_LEFT)
            ANSWER(0) &= (u8)~PAD_BYTE_A;
        if (ANSWER(2) & MOUSE_MIDDLE)
            ANSWER(0) &= (u8)~PAD_BYTE_B;
        if (ANSWER(2) & MOUSE_RIGHT)
            ANSWER(0) &= (u8)~PAD_BYTE_C;
        if (ANSWER(2) & MOUSE_START)
            ANSWER(0) &= (u8)~PAD_BYTE_START;
        pad_bytes_per_answer = pad_bytes_per_answer_saved; /* pad_ports_interrupt set it to the mouse's own bytes */
    }

    switch (pad_record_type) {
    case PORT_RAW:
        for (i = 0; i < pad_bytes_per_answer; i++)
            RAW_RECORD[i + 1] = pad_answer_start[i * pad_answer_step];
        break;
    case PORT_ANALOG:
        NOW(AnalogRecord).buttons = ANSWER(0) << 8 | ANSWER(1);
        NOW(AnalogRecord).x = ANSWER(2);
        NOW(AnalogRecord).y = ANSWER(3);
        NOW(AnalogRecord).z = ANSWER(4);
        NOW(AnalogRecord).new_presses = ~BEFORE(AnalogRecord).buttons | NOW(AnalogRecord).buttons;
        NOW(AnalogRecord).x_change = BEFORE(AnalogRecord).x - NOW(AnalogRecord).x;
        NOW(AnalogRecord).y_change = BEFORE(AnalogRecord).y - NOW(AnalogRecord).y;
        NOW(AnalogRecord).z_change = BEFORE(AnalogRecord).z - NOW(AnalogRecord).z;
        break;
    case PORT_MOUSE:
        NOW(MouseRecord).buttons = ANSWER(0) << 8 | ANSWER(1);
        NOW(MouseRecord).flags = ~ANSWER(2);
        NOW(MouseRecord).x = NOW(MouseRecord).flags & MOUSE_X_NEGATIVE ? ANSWER(3) : -ANSWER(3);
        NOW(MouseRecord).y = NOW(MouseRecord).flags & MOUSE_Y_NEGATIVE ? ANSWER(4) : -ANSWER(4);
        NOW(MouseRecord).new_presses = ~BEFORE(MouseRecord).buttons | NOW(MouseRecord).buttons;
        break;
    case PORT_KEYBOARD:
        NOW(KeyboardRecord).buttons = ANSWER(0) << 8 | ANSWER(1);
        NOW(KeyboardRecord).key_flags = ~ANSWER(2);
        NOW(KeyboardRecord).key_code = ANSWER(3);
        NOW(KeyboardRecord).new_presses = ~BEFORE(KeyboardRecord).buttons | NOW(KeyboardRecord).buttons;
        break;
    case PORT_MEGA_DRIVE_3_BUTTONS:
        NOW(ByteRecord).buttons = ANSWER(0);
        NOW(ByteRecord).new_presses = ~BEFORE(ByteRecord).buttons | NOW(ByteRecord).buttons;
        break;
    case PORT_PAD:
    case PORT_MEGA_DRIVE_6_BUTTONS:
        NOW(PadRecord).buttons = ANSWER(0) << 8 | ANSWER(1);
        NOW(PadRecord).new_presses = ~BEFORE(PadRecord).buttons | NOW(PadRecord).buttons;
        break;
    }
}

void pad_ports_reading_reset(void) {
    pad_at_type = 1;
    pad_at_long_size = 0;
    pad_at_answer = 0;
    pad_answer_goes_on = 0;
    pad_answer_complete = 0;
    pad_has_surplus = 0;
    clock_was_read = 0;
    pad_port_index = 0;
    pad_socket_index = 0;
    pad_devices_left = 0;
    smpc_continue_bits = 0;
}

/* Returns 1 without sending anything if the SMPC is busy. */
s32 smpc_request_ports(void) {
    if (SMPC_BUSY & 1)
        return 1;
    SMPC_BUSY = 1;
    SMPC_ARGUMENT(0) = smpc_command_arguments[0];
    SMPC_ARGUMENT(1) = smpc_command_arguments[1];
    SMPC_ARGUMENT(2) = smpc_command_arguments[2];
    SMPC_COMMAND = SMPC_INTBACK;
    return 0;
}

/* Marks the ports from the current one on as not connected. */
void pad_ports_clear_unread(void) {
    while (pad_port_index < pad_port_count) {
        pad_port_set_identity(NOT_CONNECTED);
        pad_port_clear_record();
        pad_port_index++;
    }
}

void pad_port_clear_record(void) {
    u32 i;

    switch (pad_record_type) {
    case PORT_RAW:
        for (i = 0; i < pad_bytes_per_answer; i++)
            RAW_RECORD[i + 1] = 0xFF;
        break;
    case PORT_ANALOG:
        NOW(AnalogRecord).buttons = 0xFFFF;
        NOW(AnalogRecord).x = 0;
        NOW(AnalogRecord).y = 0;
        NOW(AnalogRecord).z = 0;
        NOW(AnalogRecord).new_presses = 0xFFFF;
        NOW(AnalogRecord).x_change = 0;
        NOW(AnalogRecord).y_change = 0;
        NOW(AnalogRecord).z_change = 0;
        break;
    case PORT_MOUSE:
        NOW(MouseRecord).flags = 0xFFFF;
        NOW(MouseRecord).x = 0;
        NOW(MouseRecord).y = 0;
        NOW(MouseRecord).buttons = 0xFFFF;
        NOW(MouseRecord).unk_A[0] = 0xFFFF;
        NOW(MouseRecord).unk_A[1] = 0;
        NOW(MouseRecord).unk_A[2] = 0;
        NOW(MouseRecord).new_presses = 0xFFFF;
        break;
    case PORT_KEYBOARD:
        NOW(KeyboardRecord).buttons = 0xFFFF;
        NOW(KeyboardRecord).key_flags = 0xFF;
        NOW(KeyboardRecord).key_code = 0xFF;
        NOW(KeyboardRecord).new_presses = 0xFFFF;
        NOW(KeyboardRecord).unk_6 = 0xFF;
        NOW(KeyboardRecord).unk_7 = 0xFF;
        break;
    case PORT_MEGA_DRIVE_3_BUTTONS:
        NOW(ByteRecord).buttons = 0xFF;
        NOW(ByteRecord).new_presses = 0xFF;
        break;
    case PORT_PAD:
    case PORT_MEGA_DRIVE_6_BUTTONS:
        NOW(PadRecord).buttons = 0xFFFF;
        NOW(PadRecord).new_presses = 0xFFFF;
        break;
    }
}

/* Presets the response with neutral values in case it is shorter than the record needs. */
void pad_port_clear_answer(void) {
    u32 i;

    switch (pad_record_type) {
    case PORT_RAW:
        for (i = 0; i < pad_bytes_per_answer; i++)
            pad_answer_room[i] = 0xFF;
        break;
    case PORT_ANALOG:
        pad_answer_room[0] = 0xFF;
        pad_answer_room[1] = 0xFF;
        pad_answer_room[2] = 0;
        pad_answer_room[3] = 0;
        pad_answer_room[4] = 0;
        break;
    case PORT_MOUSE:
        pad_answer_room[0] = 0;
        pad_answer_room[1] = 0;
        pad_answer_room[2] = 0;
        break;
    case PORT_KEYBOARD:
        pad_answer_room[0] = 0xFF;
        pad_answer_room[1] = 0xFF;
        pad_answer_room[2] = 0;
        pad_answer_room[3] = 0;
        break;
    case PORT_MEGA_DRIVE_3_BUTTONS:
        pad_answer_room[0] = 0xFF;
        break;
    case PORT_PAD:
    case PORT_MEGA_DRIVE_6_BUTTONS:
        pad_answer_room[0] = 0xFF;
        pad_answer_room[1] = 0xFF;
        break;
    }
}

void pad_port_set_identity(u8 type) {
    switch (pad_record_type) {
    case PORT_RAW:
        RAW_RECORD[0] = type;
        break;
    case PORT_ANALOG:
    case PORT_MOUSE:
        NOW(AnalogRecord).device_type = type;
        break;
    case PORT_KEYBOARD:
        NOW(KeyboardRecord).device_type = type;
        break;
    case PORT_MEGA_DRIVE_3_BUTTONS:
        NOW(ByteRecord).device_type = type;
        break;
    case PORT_PAD:
    case PORT_MEGA_DRIVE_6_BUTTONS:
        NOW(PadRecord).device_type = type;
        break;
    }
}
