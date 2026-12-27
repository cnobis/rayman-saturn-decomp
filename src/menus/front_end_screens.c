/* Menus are drawn as LAYER_SPRITES_SECOND, which has its own color calculation ratio, so a menu can fade out while the
   still behind it stays. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "saves.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

/* color calculation ratio at which a sprite is invisible */
#define ALL_BEHIND 31

extern char logo_directory[8];
extern const char logo_file_name[12];
extern char logo_return_directory[4];
extern u16 logo_colors[16];

extern u16 sega_picture_colors[16];

extern s8 save_device_question_text[28];
extern s8 save_device_memory_text[12];
extern s8 save_device_cartridge_text[12];

void sprite_fade_out_and_wait(void) {
    s16 i;

    UNDECLARED(menu_slide_step)();
    if (reset_requested)
        return;
    vdp2_set_sprite_color_calc(0, 2);
    for (i = 0; i < 16; i++) {
        vdp2_set_color_calc_ratio(LAYER_SPRITES_SECOND, i * 2);
        frame_change_wait();
    }
    UNDECLARED(draw_list_begin)();
    draw_list_end();
    frame_change_wait();
    vdp2_set_color_calc_ratio(LAYER_SPRITES_SECOND, 0);
}

INCLUDE_ASM(main, logo_directory);

void logo_show(void) {
    vdp2_hide_nbg0();
    vdp2_hide_nbg1();
    file_system_start();
    file_enter_directory(logo_directory);
    file_load(logo_file_name, (u8 *)VDP2_MEMORY, PICTURE_BYTES_MAX);
    file_enter_directory(logo_return_directory);
    color_bank_write(LAYER_NBG0, 0, 16, logo_colors);
    fade_in_begin();
    UNDECLARED(vdp2_nbg1_show_picture)(320, 224);
    UNDECLARED(draw_list_begin)();
    UNDECLARED(logo_small_sprite_draw)(295, 85);
    draw_list_end();
    fade_in_and_wait();
    UNDECLARED(music_play_first_picture)();
    UNDECLARED(cd_track_wait_protected)();
}

void title_sound_fade_run(void) {
    run_screen(sound_fade_frame);
}

void menu_music_start(void) {
    if (menu_music_started == 0) {
        UNDECLARED(music_play_menu)();
    }
    menu_music_started = 1;
}

/* Opened from the map. Clearing current_world makes the next level reload its world even if it is the same one. The
   values that map_place and requested_level get here do not last, because map_enter and map_choose_level overwrite
   them. */
void options_screen_run(void) {
    fade_out_and_wait();
    if (reset_requested)
        return;
    UNDECLARED(title_screen_show)();
    menu_background_loaded = 0;
    UNDECLARED(music_play_menu)();
    UNDECLARED(options_begin)();
    UNDECLARED(options_place_texts)();
    run_screen(options_frame);
    UNDECLARED(options_store)();
    while (UNDECLARED(pad_start_flag)() || UNDECLARED(pad_b_live)() || pad_a_or_c()) {
        pad_read();
        UNDECLARED(draw_list_begin)();
        UNDECLARED(options_draw)();
        draw_list_end();
        UNDECLARED(menu_slide_step)();
        frame_change_wait();
    }
    fade_out_and_wait();
    CALLED_AS(s32 (*)(u16), sound_apply_volume_setting)(button_config.effects_volume);
    CALLED_AS(s32 (*)(u16), sound_apply_stereo_setting)(button_config.stereo);
    CALLED_AS(s32 (*)(u16), music_apply_volume_setting)(button_config.music_volume);
    fade_in_begin();
    current_map_place = map_place;
    map_place = current_world;
    requested_level = current_level;
    current_world = 0;
}

#define SEGA_FRAMES 120
#define SEGA_FADE_FRAMES 32

/* Shown when the game returns to the title. It is skipped at power-on, after the player has backed out of the menus,
   and for good once the game was reset. */
void sega_picture_show(void) {
    s16 i;

    UNDECLARED(sega_picture_load)();
    vdp2_hide_nbg0();
    vdp2_hide_nbg1();
    vdp2_set_color_calc_ratio(LAYER_NBG3, ALL_BEHIND);
    vdp2_set_color_offset(1, LAYER_NBG3, 0, 0, 0);
    vdp2_set_cycle_patterns(usual_cycle_patterns);
    layer_setup_clear(&nbg3_settings);
    nbg3_settings.shown = 0;
    layer_setup_apply(LAYER_NBG3, &nbg3_settings);
    color_bank_write(LAYER_NBG0, 0, 16, sega_picture_colors);
    vdp2_set_sprite_color_calc(0, 2);
    vdp2_set_color_calc_ratio(LAYER_SPRITES_SECOND, ALL_BEHIND);
    UNDECLARED(draw_list_begin)();
    UNDECLARED(sega_picture_draw)();
    UNDECLARED(logo_small_sprite_draw)(216, 96);
    draw_list_end();
    for (i = 0; i < SEGA_FRAMES; i++) {
        if (i < SEGA_FADE_FRAMES)
            vdp2_set_color_calc_ratio(LAYER_SPRITES_SECOND, SEGA_FADE_FRAMES - 1 - i);
        vdp2_set_color_offset(0, LAYER_SPRITES | LAYER_NBG1 | LAYER_NBG0, 0, 0, 0);
        frame_change_wait();
    }
    sprite_fade_out_and_wait();
    UNDECLARED(draw_list_begin)();
    draw_list_end();
}

INCLUDE_ASM(main, save_device_question_text);

s16 save_device_question_frame(void) {
    s16 done = 0; /* The dead store is in the original. */

    UNDECLARED(menu_slide_step)();
    text_draw(save_device_question_text, 160, 124, 2, 0);
    text_draw(save_device_memory_text, 160, 157, 2, 0);
    text_draw(save_device_cartridge_text, 160, 179, 2, 0);
    UNDECLARED(save_device_mark_draw)();
    UNDECLARED(save_question_move_choice)();
    pad_read();
    if (button_wait_frames != 0)
        button_wait_frames--;
    done = pad_a_or_c() && button_wait_frames == 0;
    if (done)
        UNDECLARED(sound_play)(SOUND_MENU_CHOOSES);
    return done;
}

void save_device_question_run(void) {
    menu_repeat_frames = 0;
    button_wait_frames = 10;
    question_choice = 1;
    UNDECLARED(menu_slide_start)();
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_QUESTIONS);
    run_screen(save_device_question_frame);
    while (pad_held)
        pad_read();
    if (question_choice == 2)
        save_device = 1;
    else
        save_device = 0;
    sprite_fade_out_and_wait();
}
