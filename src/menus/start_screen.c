#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

extern u16 start_screen_colors[256];
extern s8 pause_menu_text[38];

/* start_screen_update sets screen_finished as soon as Start is pressed. start_screen_object_update clears it again
   and sets it for good when the object has taken its place. direction_inputs is 1 during the fade-in. */
s16 start_screen_frame(void) {
    s16 done;

    pad_read();
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_START_SCREEN);
    if (direction_inputs == 1 && fade_frames_left == 0)
        direction_inputs = 0;
    frame_dividers_advance();
    UNDECLARED(fade_update)();
    UNDECLARED(menu_stub)();
    UNDECLARED(title_object_draw)();
    UNDECLARED(start_screen_update)();
    start_screen_object_update();
    done = screen_finished && fade_frames_left == 0;
    return done;
}

void start_screen_run(void) {
    UNDECLARED(start_screen_load_files)();
    direction_inputs = 1;
    music_play_press_start();
    start_screen_object_init();
    UNDECLARED(menu_slide_start)();
    UNDECLARED(run_screen)(start_screen_frame);
}

void start_screen_end_stub(void) {
}

/* Both tests are always true. */
void start_screen_show(void) {
    if (always_one_first())
        pad_read();
    if (always_one_first() && CALLED_AS(int (*)(), always_one_second)(0))
        color_bank_write(LAYER_SPRITES, 0, 256, start_screen_colors);
    start_screen_run();
    screen_finished = 0;
    vdp2_set_priority(LAYER_SPRITES_SECOND, 7);
    vdp2_set_priority(LAYER_NBG3, 6);
    vdp2_set_priority(LAYER_SPRITES_THIRD, 5);
    vdp2_set_priority(LAYER_NBG0, 4);
    vdp2_set_priority(LAYER_SPRITES, 3);
    vdp2_set_priority(LAYER_NBG1, 2);
    start_screen_end_stub();
}

INCLUDE_ASM(main, pause_menu_text);

/* Never called. */
void text_draw_pause(void) {
    if (!pad_b(0) || !pad_b(1))
        UNDECLARED(text_draw)(pause_menu_text, 160, 112, 2, 1);
}

/* for game/ending_pictures.c */
INCLUDE_ASM(main, ending_picture_file_names);

void game_clear_demo_flags(void) {
    demo_state.recording = 0;
    demo_state.playing = 0;
    player_override = 0;
    in_subdirectory = 0;
}

/* Never called. */
void unused_stub_2(void) {
}

/* Never called. */
void unused_stub_3(void) {
}
