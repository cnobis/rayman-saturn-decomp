/* Sega's Cinepak library. A film file starts with a header that has one entry per frame or piece of sound. Their data
   follows.

   The file is loaded through a ring buffer in work RAM. Frames are decoded from there to an address the caller sets
   (VDP1 memory in the movie player). Sound is copied on into a second ring in sound memory, which the sound driver
   plays in a loop. The film's clock is the number of samples the driver has played, or the vblank count if there is no
   sound.

   A caller creates a film, starts it and calls film_step in a loop. Whenever film_frame_is_ready returns 1, it displays
   the frame and calls film_frame_was_shown, which frees the decoder to overwrite it. */
#ifndef LIB_SEGA_FILM_H
#define LIB_SEGA_FILM_H

#include "lib/sega_dma.h"
#include "lib/sega_stream.h"
#include "types.h"

#define FILM_MAX 32

/* The driver reports its position in blocks of this many samples. */
#define SOUND_BLOCK_SAMPLES 4096

/* Sound memory addresses only ever advance by whole halfwords. */
#define WHOLE_HALFWORDS(bytes) ((bytes) / 2 * 2)

/* FilmState.play_state */
enum {
    FILM_NONE = -1, /* returned for a missing film */
    FILM_CREATED = 0,
    FILM_PAUSED = 1,
    FILM_BEGUN = 2,       /* waiting for the header */
    FILM_HEADER_READ = 3, /* waiting for the first entry and FilmSetup.bytes_before_start */
    FILM_PLAYING = 4,
    FILM_ENDED = 5
};

/* FilmWork.source_type */
enum {
    FILM_FROM_MEMORY = 0,
    FILM_FROM_STREAM = 2
};

/* Argument of film_set_pause */
enum {
    FILM_COMMAND_PAUSE,
    FILM_COMMAND_PAUSE_AT_KEY_FRAME,
    FILM_COMMAND_RESUME
};

/* Result of film_next_state for the film queued behind the running one */
enum {
    FILM_NEXT_READY,
    FILM_NEXT_LOADING,
    FILM_NEXT_MISSING,
    FILM_NEXT_HEADER_TOO_LARGE
};

/* Used for both copies (disc to ring buffer and ring buffer to sound memory). The second has no SCU mode: choosing it
   reports an error, and the sound is then copied by the loop. */
typedef enum {
    FILM_COPY_BY_LOOP,
    FILM_COPY_BY_CPU_DMA,
    FILM_COPY_BY_SCU_DMA
} FilmCopyMode;

enum {
    FILM_ERROR_NO_FREE_HANDLE = 0x101,
    FILM_ERROR_BUFFER_TOO_SMALL = 0x102,
    FILM_ERROR_LIBRARY_NOT_STARTED = 0x103,
    FILM_ERROR_NOT_IN_USE = 0x201,
    FILM_ERROR_OTHER_SOURCE = 0x202,     /* streamed film where one in memory is expected, or the reverse */
    FILM_ERROR_ENTRY_TOO_LARGE = 0x301,  /* larger than the join area behind the ring buffer */
    FILM_ERROR_HEADER_TOO_LARGE = 0x302, /* header and largest entry do not fit the buffer together */
    FILM_ERROR_NOT_A_FILM = 0x303,
    FILM_ERROR_SOUND_RING_TOO_SHORT = 0x304, /* under 3/4 second */
    FILM_ERROR_SOUND_RING_SIZE = 0x305,      /* must be 2 to 16 whole blocks */
    FILM_ERROR_BAD_FRAME = 0x401,
    FILM_ERROR_BAD_STRIP = 0x402,
    FILM_ERROR_BAD_ARGUMENT = 0x503,
    FILM_ERROR_NO_FILM = 0x504,
    FILM_ERROR_NEXT_HAS_BEGUN = 0x601,
    FILM_ERROR_NEXT_SOUND_DIFFERS = 0x602,
    FILM_ERROR_NEXT_TIME_RATE_DIFFERS = 0x603,
    FILM_ERROR_NO_NEXT_FILM = 0x605,
    FILM_ERROR_NOT_PLAYING = 0x701, /* nor paused */
    FILM_ERROR_MODE_NOT_SUPPORTED = 0x801,
    FILM_ERROR_SOUND_DMA_FAILED = 0x802,
    FILM_ERROR_ENTRY_NOT_LOADED = 0xA01,
    FILM_ERROR_ENTRY_IS_SOUND = 0xA02
};

/* Sound entries have ENTRY_IS_SOUND as their time. In a frame's time the top bit marks a delta frame, one that only
   changes the frame before it. */
typedef struct {
    s32 offset; /* from the end of the header */
    s32 size;
    s32 time;
    s32 duration;
} FilmEntry;

#define ENTRY_IS_SOUND (-1)
#define IS_KEY_FRAME(time) ((u32)(time) >> 31 ^ 1)
#define TIME_MASK 0x7FFFFFFF

/* The start of a film file */
typedef struct {
    s32 tag; /* four letters */
    u32 header_size;
    s32 unk_8[4];
    s32 frame_format; /* 0 without video */
    s32 height;
    s32 width;
    u8 color_depth;    /* 24, anything else means 15 */
    u8 sound_channels; /* 1 or 2 */
    u8 sample_bits;    /* 8 or 16 */
    u8 unk_27;
    s32 sample_rate;       /* Hz in the upper halfword, 0 without sound */
    s32 transparent_color; /* 8 bits per component, valid if bit 31 is set */
    s32 unk_30;
    s32 unk_34;
    s32 time_rate; /* time units per second */
    u32 entry_count;
    FilmEntry entries[1]; /* [entry_count] */
} FilmHeader;

typedef struct {
    s32 buffer_address; /* ring buffer with the header in front and the join area behind */
    u32 buffer_size;
    u32 bytes_before_start; /* playback waits until this much is loaded */
    s32 frame_target;       /* where frames are decoded to */
    s32 frame_pitch;        /* bytes per line */
    s32 sound_enabled;
    s32 sound_command_entry; /* command slot of the sound driver (0 to 7) */
    s32 sound_slot;          /* PCM slot of the sound driver (0 to 7) */
    s32 sound_ring_address;  /* in sound memory. For stereo a second ring follows it */
    u32 sound_ring_samples;
    s32 sound_pan;    /* 0 to 31 (the driver's encoding) */
    s32 sound_volume; /* 0 to 7 */
    s32 unk_30;       /* unused */
} FilmSetup;

typedef struct {
    s32 target;
    s32 source;
    s32 count; /* in longs */
} FilmDma;

typedef struct {
    s32 tag; /* four letters (never read) */
    s32 play_state;
    s32 frame_ready; /* waiting for the caller to show it */
    s32 entry_index; /* next entry to load */
    s32 frame_count; /* frames decoded or skipped */
    u32 header_size;
    s32 shown_is_key; /* of the frame last given to the caller */
    s32 decoded_is_key;
    s32 frame_waiting; /* a decoded frame is waiting for its time */
    s32 decoded_time;
    s32 decoded_duration;
    s32 no_frames;
    s32 no_sound;
    s32 color_depth; /* 24 or 15 (0 until the caller or the header sets it) */
    s32 pause_at_key_frame;
    s32 decode_on_time;     /* 1 delays decoding until the frame is due */
    s32 keep_all_frames;    /* 0 lets late frames be skipped */
    s32 transparency_limit; /* largest color distance that still counts as transparent */
    u32 written_bytes;      /* totals since the film began (header included) */
    s32 consumed_bytes;
    u32 write_address;
    u32 read_address;
    u32 ring_start;
    u32 ring_end;
    u32 header_area_size; /* header rounded up to whole sectors */
    u32 ring_size;
    u32 join_area_size; /* room behind the ring for an entry that wraps around */
    s32 has_sound;
    u32 sound_ring_size; /* bytes per channel */
    u32 sound_ring_end;
    u32 sound_write_address;
    u32 sample_rate;
    s32 sound_block_count; /* blocks of SOUND_BLOCK_SAMPLES played since the sound was started */
    s32 silence_appended;
    s32 written_samples;
    s32 start_sample;         /* first sample of this film, when it continues the sound of another */
    s32 samples_before_pause; /* played before the last pause. sound_block_count restarts after it */
    s32 block_start_count;    /* timer when the current block began */
    s32 timer_rate;           /* timer steps per second (see film_time.c) */
    s32 sound_copy_mode;      /* FilmCopyMode */
    s32 sound_copy_busy;
    s32 sound_copy_bytes; /* per channel (added to written_samples when the copy ends) */
    s32 bytes_to_consume;
    s32 sound_copy_index; /* part being copied (counts down to 0) */
    FilmDma sound_copy_parts[4];
    s32 start_vblank; /* vblank count at time 0 */
    s32 pause_vblank;
    s32 shown_end_time; /* when the frame last given to the caller is over */
    s32 counts_tag;     /* four letters. Heads the statistics, which nothing uses */
    s32 skipped_frame_count;
    s32 sound_underrun_count; /* times the driver ran past the written samples */
    s32 step_count;
    s32 wait_count;
    s32 missing_data_count;
    u32 longest_delay; /* worst lateness of a frame, and which frame it was */
    s32 longest_delay_frame;
} FilmState;

typedef struct {
    FilmSetup setup;
    FilmState state;
    FilmHeader *header;
    s32 source_type;
    Stream *stream;
    s32 load_size;         /* sectors to collect before a copy is started */
    s32 last_held_sectors; /* sectors in the CD block's buffer at the last step, or -1 */
    s32 load_copy_busy;
    s32 load_copy_sectors;
    s32 load_address; /* destination of the next sectors, and the bytes free there */
    s32 load_room;
    s32 loaded_bytes;
    s32 (*copy_routine)();
    void (*start_routine)(); /* different for films from memory and from a stream */
    void (*step_routine)();
    s32 (*preload_routine)();
    void (*load_size_routine)();
    void (*load_mode_routine)();
    s32 **code_tables[4];            /* middle of each row below (indexed by signed codes) */
    s32 *code_table_entries[4][256]; /* address of each code's colors */
    s32 block_colors[1];             /* codebooks. The caller's memory continues past the end of the struct */
} FilmWork;

typedef struct {
    FilmWork *work;
} Film;

/* Filled in by the caller. */
typedef struct {
    FilmWork *work;
    s32 work_size;
    s32 buffer_address;
    s32 buffer_size;
    s32 sound_ring_address;
    s32 sound_ring_samples;
} FilmMemory;

extern Film film_handles[];
extern u32 films_in_use;        /* one bit per handle */
extern u32 film_number_bits[];  /* 1 << n */
extern Film *film_waiting_next; /* queued to follow the running film */
extern s32 film_stream_loader_ready;
extern s32 film_error_code; /* the last one */

extern s32 film_vblank_count;
extern s32 film_sound_dma_busy;
extern s32 film_sound_scu_dma_busy; /* for the SCU (always 0) */

/* lib/sega_film/film.c */
s32 film_library_init(void);
void film_step(Film *film);
void film_count_vblank(void);
void film_start(Film *film);
void film_set_volume(Film *film, s32 volume);
void film_set_frame_target(Film *film, s32 target, s32 pitch);
s32 film_get_state(Film *film);
FilmHeader *film_get_header(Film *film);
s32 film_frame_is_ready(Film *film);
void film_frame_was_shown(Film *film);
void film_set_error_callback(void (*routine)(), s32 argument);
s32 film_preload_header(Film *film);
void film_set_color_depth(Film *film, s32 depth);

/* lib/sega_film/film_stream.c */
Film *film_create_from_stream(FilmMemory *memory, Stream *stream);
void film_destroy_with_stream(Film *film);

/* lib/sega_film/film_handles.c */
void film_report_error(s32 error);
s32 film_error_get(void);
void film_error_set_callback(void (*routine)(), s32 argument);
void film_apply_sound_copy_mode(Film *film, s32 mode);
void film_work_init(void);
void film_destroy_all(void);
void film_vblank_tick(void);
Film *film_create(FilmWork *memory, s32 size, FilmSetup *setup);
void film_release(Film *film);

/* lib/sega_film/film_ring.c */
void film_ring_free_space(Film *film, s32 *address, s32 *to_end, s32 *free);
void film_ring_note_written(Film *film, s32 bytes);
void film_ring_join_ends(Film *film, u32 address, u32 size);
void film_ring_consume(Film *film, s32 bytes);
void film_ring_consume_later(Film *film, s32 bytes);

/* lib/sega_film/film_playback.c */
FilmWork *film_get_work(Film *film);
FilmState *film_get_state_record(Film *film);
FilmHeader *film_get_header_record(Film *film);
void film_begin(Film *film);
void film_sound_copy_step(Film *film);
void film_sound_copy_finish(Film *film);
void film_end(Film *film);
void film_pause(Film *film);
void film_resume(Film *film);
void film_pause_or_resume(Film *film, s32 command);
s32 film_read_header(Film *film);
void film_begin_playing(Film *film);
void film_apply_color_depth(Film *film, s32 depth);
void film_apply_sound_pan(Film *film, s32 pan);
void film_apply_volume(Film *film, s32 volume);
void film_apply_transparency_limit(Film *film, s32 limit);
s32 film_continue_into_next(Film *film, Film *next);
void film_next_set(Film *film);
Film *film_next_get(void);
s32 film_next_state(void);
void film_next_start(Film *film);
Film *film_by_number(s32 number);

/* lib/sega_film/film_advance.c */
void film_decode_entry(Film *film, s32 index);
void film_advance(Film *film);

/* lib/sega_film/film_time.c */
void film_timer_init(void);
s32 film_sound_note_block(Film *film);
s32 film_sound_samples_played(Film *film);
void film_current_time(Film *film, s32 *time, s32 *count);
void film_sound_time(Film *film, s32 *time, s32 *samples);

/* lib/sega_film/film_decode.c */
void film_build_clamp_tables(void);
s32 film_decode_cinepak(u8 *data, s32 target, s32 pitch, u8 *colors, s32 unused, s32 depth, s32 ***tables,
                        u32 transparent_color, s32 transparency_limit);

/* lib/sega_film/memory_moves.c */
void fill_halfwords_down(s16 *to, s32 value, s32 count);
void copy_longs_down(s32 *to, s32 *from, s32 count);
void rotate_bytes(u8 *spare, u8 *data, s32 count, s32 shift);
void rotate_longs(s32 *spare, s32 *data, s32 count, s32 shift);

/* lib/sega_film/film_sound.c */
void film_sound_update_controls(Film *film, s32 volume, s32 pan);
void film_sound_stop(Film *film);
void film_sound_copy_loop(FilmState *state, FilmWork *work, FilmHeader *header, u32 to, u32 from, s32 bytes);
void film_sound_rotate_ring(s32 spare, s32 room, s32 ring, s32 ring_size, s32 shift);
void film_sound_room(Film *film, u32 *first, u32 *second, u32 *to_end, u32 *free);
void film_sound_note_written(Film *film, u32 bytes);

#endif
