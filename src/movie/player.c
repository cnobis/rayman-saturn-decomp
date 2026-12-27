/* Plays one film and returns to the game. The film library reads the file through a stream, decodes the frames into
   VDP1 memory and copies the audio to sound RAM. */
#include "common.h"
#include "camera.h"
#include "draw_command.h"
#include "lib/bios.h"
#include "lib/libc.h"
#include "lib/sega_cd.h"
#include "lib/sega_file.h"
#include "lib/sega_film.h"
#include "lib/sega_pad.h"
#include "lib/sega_sound.h"
#include "lib/sega_stream.h"
#include "lib/sega_vdp.h"
#include "movie.h"
#include "pad.h"

/* The sprite in movie_draw_commands[3] points to the same address. */
#define FILM_FRAME (VDP1_MEMORY + 0x40380)

/* The VDP1's draw end interrupt: BIOS vector and bit in the SCU's mask */
#define DRAW_END_VECTOR 77
#define DRAW_END_BIT 0x2000

#define MAX_OPEN_FILES 5
#define MAX_GROUPS 12
#define MAX_STREAMS 24
#define MAX_DIRECTORY_ENTRIES 300

typedef struct {
    StreamWork work;
    StreamGroup groups[MAX_GROUPS];
    Stream streams[MAX_STREAMS];
} StreamMemory;

extern volatile s32 movie_draw_has_ended;
extern DrawCommand movie_draw_commands[5];
extern PadSample movie_pad_records[2];  /* one for each port, then the work area of the library */
extern volatile u16 movie_buttons_held; /* PAD_ bits */
extern u16 movie_pad_inverted;          /* the same, but for any kind of peripheral */
extern u8 movie_tray_open;

extern Film *movie_current_film;
extern u8 movie_film_work[12688];
extern u8 movie_film_ring[0x32000];

extern DirectoryTable movie_root_directory;
extern NamedDirectoryEntry movie_root_entries[MAX_DIRECTORY_ENTRIES];
extern DirectoryTable movie_file_directory;
extern NamedDirectoryEntry movie_directory_entries[MAX_DIRECTORY_ENTRIES];
/* Room for one file only, although the library is told of five. The player never opens more than one. */
extern FileWork movie_file_work;
extern StreamMemory movie_stream_work;
extern StreamGroup *movie_stream_group;

extern u8 movie_sound_program[];
extern u8 movie_sound_map[];

void movie_player_init_display(void);
void movie_player_place_frame(s32 width, s32 height);
void movie_player_load_sound(void);
void movie_player_open_disc(const char *directory);
Stream *movie_player_open_file(const char *name);
void movie_player_enter_directory(const char *name);
void movie_player_close_file(Stream *stream);
void movie_player_ignore_file_error(void);
void movie_player_ignore_stream_error(void);
void movie_player_read_pad(void);

/* Waits for the next draw end interrupt. It only compiles to the original code with both locals. */
#define WAIT_FOR_DRAWING()                               \
    {                                                    \
        volatile s32 *drawn = &movie_draw_has_ended;     \
        s32 ended;                                       \
                                                         \
        *drawn = 0;                                      \
        for (ended = *drawn; ended == 0; ended = *drawn) \
            ;                                            \
    }

void movie_player_ignore_error(void) {
}

/* SYS_EXECDMP starts the console's own menu. */
void movie_player_check_reset(void) {
    if (movie_tray_open == 1)
        SYS_EXECDMP();
    if ((movie_buttons_held & PAD_A) && (movie_buttons_held & PAD_B) && (movie_buttons_held & PAD_C)
        && (movie_buttons_held & PAD_START))
        SYS_EXECDMP();
}

/* With can_skip, holding Start, A, B or C fades the film out. If the film cannot be opened, the function returns with
   the draw end interrupt still installed. */
void movie_player_run(const char *name, u8 can_skip, const char *directory) {
    FilmMemory memory;
    s32 is_closed; /* also 1 before the film is opened */
    Stream *stream;
    FilmHeader *header;
    s32 width;
    s16 fade;
    u8 volume;

    movie_draw_has_ended = 0;
    is_closed = 1;
    movie_player_load_sound();
    movie_player_init_display();
    film_library_init();
    film_set_error_callback(movie_player_ignore_error, 0);
    do {
        if (is_closed) {
            movie_player_open_disc(directory);
            stream = movie_player_open_file(name);
            if (stream == 0)
                return;
            memory.work = (FilmWork *)movie_film_work;
            memory.work_size = sizeof(movie_film_work);
            memory.buffer_address = (s32)movie_film_ring;
            memory.buffer_size = sizeof(movie_film_ring);
            memory.sound_ring_address = 0x25A20000;
            memory.sound_ring_samples = 0x10000;
            movie_current_film = film_create_from_stream(&memory, stream);
            if (movie_current_film == 0)
                return;
            film_set_color_depth(movie_current_film, 15);
            film_preload_header(movie_current_film);
            header = film_get_header(movie_current_film);
            width = header->width;
            movie_player_place_frame(width, header->height);
            film_set_frame_target(movie_current_film, FILM_FRAME, width * 2);
            film_start(movie_current_film);
            is_closed = 0;
        }
        film_step(movie_current_film);
        if (film_frame_is_ready(movie_current_film) == 1) {
            movie_player_read_pad();
            movie_player_check_reset();
            frame_change_wait();
            WAIT_FOR_DRAWING();
            film_frame_was_shown(movie_current_film);
        }
        if (film_get_state(movie_current_film) == FILM_ENDED) {
            film_destroy_with_stream(movie_current_film);
            movie_player_close_file(stream);
            is_closed = 1;
        }
        if (((movie_buttons_held & PAD_START) || (movie_buttons_held & PAD_A) || (movie_buttons_held & PAD_B)
             || (movie_buttons_held & PAD_C)) && can_skip == 1) {
            vdp2_set_color_offset(0, LAYER_SPRITES, 0, 0, 0);
            /* The fade takes 16 frames. The library's volume goes from 7 to 3 in that time and never reaches 0. */
            fade = 0;
            volume = 127;
            while (film_get_state(movie_current_film) != FILM_ENDED && fade > -248) {
                film_step(movie_current_film);
                if (film_frame_is_ready(movie_current_film) == 1) {
                    volume -= 4;
                    film_set_volume(movie_current_film, volume / 16);
                    movie_player_read_pad();
                    movie_player_check_reset();
                    vdp2_set_color_offset(0, LAYER_SPRITES, fade, fade, fade);
                    fade -= 16;
                    frame_change_wait();
                    WAIT_FOR_DRAWING();
                    film_frame_was_shown(movie_current_film);
                }
            }
            film_destroy_with_stream(movie_current_film);
            movie_player_close_file(stream);
            is_closed = 1;
        }
    } while (is_closed == 0);
    SYS_CHGSCUIM(-1, DRAW_END_BIT);
    SYS_SETUINT(DRAW_END_VECTOR, 0);
    SYS_CHGSCUIM(~DRAW_END_BIT, 0);
    frame_change_set_interval(1);
}

/* Puts the sprites in front of a black back screen and installs the vblank and draw end interrupts. This is in assembly
   because it changes the interrupt mask in SR. */
INCLUDE_ASM(cpk, movie_player_init_display);

void movie_player_place_frame(s32 width, s32 height) {
    s32 x;
    s32 y;
    s32 right;
    s32 bottom;

    movie_draw_commands[3].size = ((u32)width >> 3 << 8) | height;
    x = (u32)(SCREEN_WIDTH - width) >> 1;
    y = (u32)(SCREEN_HEIGHT - height) >> 1;
    right = x + width - 1;
    bottom = y + height - 1;
    movie_draw_commands[3].x = x;
    movie_draw_commands[3].y = y;
    movie_draw_commands[3].x2 = right;
    movie_draw_commands[3].y2 = y;
    movie_draw_commands[3].x3 = right;
    movie_draw_commands[3].y3 = bottom;
    movie_draw_commands[3].x4 = x;
    movie_draw_commands[3].y4 = bottom;
    memcpy((void *)VDP1_MEMORY, movie_draw_commands, sizeof(movie_draw_commands));
}

/* The interrupts enter this function and the next through assembly stubs that save the registers. */
void movie_player_vblank_start(void) {
    film_count_vblank();
    display_vblank_start();
}

void movie_player_vblank_end(void) {
    CdStatus status;

    cd_command_get_status(&status);
    if (status.status == CD_STATUS_OPEN)
        movie_tray_open = 1;
    display_vblank_end();
    pad_ports_init(1, 2, 0, 2, (u8 *)movie_pad_records, 0);
}

void movie_player_draw_ended(void) {
    movie_draw_has_ended = 1;
}

void movie_player_load_sound(void) {
    SoundSetup setup;

    setup.program = movie_sound_program;
    setup.program_size = 0x50CE;
    setup.area_map = movie_sound_map;
    setup.area_map_words = 82;
    movie_sound_driver_load(&setup);
    movie_sound_change_map(0);
}

void movie_player_open_disc(const char *directory) {
    movie_root_directory.type = NAMED_ENTRIES;
    movie_root_directory.entries = movie_root_entries;
    movie_root_directory.max_entries = MAX_DIRECTORY_ENTRIES;
    if (file_library_init(MAX_OPEN_FILES, &movie_file_work, &movie_root_directory) >= 0) {
        movie_player_enter_directory(directory);
        stream_library_init(MAX_GROUPS, MAX_STREAMS, &movie_stream_work.work);
        file_set_error_callback(movie_player_ignore_file_error, 0);
        stream_set_error_callback(movie_player_ignore_stream_error, 0);
        movie_stream_group = stream_group_create();
        if (movie_stream_group != 0) {
            stream_group_set_play(movie_stream_group, 0, NO_LIMIT);
            stream_group_select(movie_stream_group);
        }
    }
}

/* The key matches every sector of the file. */
Stream *movie_player_open_file(const char *name) {
    StreamKey key;
    s32 file_id = file_find_name(name);

    key.file_number = key.channel = key.submode_mask = key.submode_value = key.coding_mask = key.coding_value =
        STREAM_KEY_ANY;
    return stream_open_file(movie_stream_group, file_id, &key, OPEN_TO_PLAY_ONCE);
}

void movie_player_enter_directory(const char *name) {
    s32 file_id = file_find_name(name);

    movie_file_directory.type = NAMED_ENTRIES;
    movie_file_directory.entries = movie_directory_entries;
    movie_file_directory.max_entries = MAX_DIRECTORY_ENTRIES;
    file_read_directory(file_id, &movie_file_directory);
    file_set_directory(&movie_file_directory);
}

void movie_player_close_file(Stream *stream) {
    stream_close(stream);
}

void movie_player_ignore_file_error(void) {
}

void movie_player_ignore_stream_error(void) {
}

void movie_player_read_pad(void) {
    u16 buttons;

    movie_buttons_held = 0;
    buttons = movie_pad_records[0].buttons;
    movie_pad_inverted = ~buttons;
    if (movie_pad_records[0].peripheral_id == 0)
        movie_buttons_held = movie_pad_inverted;
}
