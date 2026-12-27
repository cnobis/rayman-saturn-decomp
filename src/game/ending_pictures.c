/* The stills of the ending. Six of them crossfade under the scrolling credits, with NBG0 and NBG1 taking turns: the
   next picture is laid out on the layer behind, the front layer becomes transparent over 32 frames, and the two swap
   priorities. All six are loaded at the start (one file per layer). */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/sega_file.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "saves.h"
#include "sound.h"
#include "text.h"

/* Each layer has 256 KB of VRAM for 16x16 tiles of 512 bytes, with the map at the end. vdp2_map_picture surrounds a
   picture with tile 507, which is filled with white here. */
#define NBG1_MEMORY VDP2_MEMORY
#define NBG0_MEMORY (VDP2_MEMORY + 0x40000)
#define NBG1_BORDER_TILE (NBG1_MEMORY + 507 * TILE_BYTES)
#define NBG0_BORDER_TILE (NBG0_MEMORY + 507 * TILE_BYTES)
#define NBG0_MAP (NBG0_MEMORY + 0x3F800)

#define PICTURE_COUNT 6

extern s16 ending_picture_mix; /* color calculation ratio of the front layer */
extern const char ending_pictures_nbg1_file_name[12];
extern const char ending_pictures_nbg0_file_name[12];
extern const char ending_save_picture_name[12];

/* ending_picture_layer already names the layer for the picture after this one, which is the front layer of this fade.

   credits_update starts a fade to black after every page of text. Holding that fade keeps the colors. The next picture
   is due when the fade ends. */
s16 ending_pictures_update(void) {
    u8 done;

    if (ending_picture_mix != UNMIXED) {
        if (ending_picture_layer == 0)
            vdp2_set_color_calc_ratio(LAYER_NBG0, (u8)ending_picture_mix);
        else
            vdp2_set_color_calc_ratio(LAYER_NBG1, (u8)ending_picture_mix);
        ending_picture_mix++;
        if (ending_picture_mix == UNMIXED) {
            if (ending_picture_layer == 0) {
                vdp2_set_priority(LAYER_NBG1, 4);
                vdp2_set_priority(LAYER_NBG0, 2);
            } else {
                vdp2_set_priority(LAYER_NBG0, 4);
                vdp2_set_priority(LAYER_NBG1, 2);
            }
            vdp2_set_color_calc_ratio(LAYER_NBG0, UNMIXED);
            vdp2_set_color_calc_ratio(LAYER_NBG1, UNMIXED);
        }
    }
    if (fade_to_black == 1 && fade_frames_left == 32 && fade_held == 0)
        fade_held = 1;
    UNDECLARED(fade_update)();
    credits_update();
    UNDECLARED(credits_draw)();
    done = screen_finished;
    screen_finished = 0;
    return done != 0;
}

void vdp2_nbg0_map_for_pictures(void) {
    layer_select(LAYER_NBG0);
    layer_setup_clear(&vdp2_layer_settings);
    vdp2_layer_settings.shown = 1;
    vdp2_layer_settings.big_tiles = 1;
    vdp2_layer_settings.one_word_names = 1;
    vdp2_layer_settings.character_only = 1;
    vdp2_layer_settings.plane_size = 0;
    vdp2_layer_settings.color_mode = 3;
    vdp2_layer_settings.bitmap = 0;
    vdp2_layer_settings.over_mode = 1;
    vdp2_layer_settings.maps[0] = NBG0_MAP;
    vdp2_layer_settings.maps[1] = NBG0_MAP;
    vdp2_layer_settings.maps[2] = NBG0_MAP;
    vdp2_layer_settings.maps[3] = NBG0_MAP;
    layer_setup_apply(LAYER_NBG0, &vdp2_layer_settings);
    layer_finish();
    frame_change_wait();
}

void vdp2_prepare_picture_layers(void) {
    LineTable line_table;
    u16 i;
    u8 *bytes;

    UNDECLARED(vdp2_nbg1_map_for_pictures)();
    level_scroll_set_up_layer();
    vdp2_nbg0_map_for_pictures();
    layer_select(LAYER_NBG1);
    layer_lines_clear(&line_table);
    line_table.use_step = 0;
    line_table.use_x = 0;
    line_table.use_y = 0;
    line_table.use_columns = 0;
    layer_lines_apply(&line_table);
    layer_finish();
    layer_select(LAYER_NBG0);
    layer_lines_clear(&line_table);
    line_table.use_step = 0;
    line_table.use_x = 0;
    line_table.use_y = 0;
    line_table.use_columns = 0;
    layer_lines_apply(&line_table);
    layer_finish();
    bytes = (u8 *)NBG1_BORDER_TILE;
    for (i = 0; i < TILE_BYTES; i++)
        bytes[i] = 255;
    bytes = (u8 *)NBG0_BORDER_TILE;
    for (i = 0; i < TILE_BYTES; i++)
        *bytes++ = 255;
}

INCLUDE_ASM(main, ending_pictures_nbg1_file_name);

void ending_pictures_show(void) {
    credits_reset();
    vdp2_set_priority(LAYER_NBG0, 2);
    vdp2_set_priority(LAYER_NBG1, 4);
    vdp2_prepare_picture_layers();
    ending_picture_layer = 1;
    ending_picture_mix = UNMIXED;
    if (in_subdirectory) {
        file_enter_directory(picture_parent_directory);
        in_subdirectory = 0;
    }
    file_enter_directory(pictures_directory_name);
    file_load(ending_pictures_nbg1_file_name, (u8 *)NBG1_MEMORY, 233984);
    file_load(ending_pictures_nbg0_file_name, (u8 *)NBG0_MEMORY, 222208);
    file_enter_directory(picture_parent_directory);
    UNDECLARED(music_play_picture_story)();
    fade_held = 0;
    while (layer_picture_number < PICTURE_COUNT) {
        ending_picture_lay_out();
        layer_picture_number++;
        ending_picture_layer = !ending_picture_layer;
        UNDECLARED(fade_in_begin_without_sprites)();
        if (layer_picture_number != 1)
            ending_picture_mix = 0;
        UNDECLARED(run_screen_far_list)(ending_pictures_update);
        screen_finished = 0;
    }
    fade_held = 0;
    UNDECLARED(fade_out_and_wait)();
    UNDECLARED(fade_in_begin)();
    level_scroll_set_up_layer();
    vdp2_set_priority(LAYER_NBG0, 4);
    vdp2_set_priority(LAYER_NBG1, 2);
    file_close(started_file);
}

INCLUDE_ASM(main, ending_save_picture_name);

void ending_save_picture_show(void) {
    s16 i;

    vdp2_nbg0_map_for_pictures();
    UNDECLARED(vdp2_hide_nbg1)();
    UNDECLARED(draw_list_begin)();
    draw_list_end();
    if (in_subdirectory) {
        file_enter_directory(picture_parent_directory);
        in_subdirectory = 0;
    }
    file_enter_directory(pictures_directory_name);
    ending_picture_layer = 0;
    layer_picture_number = 0;
    file_load(ending_save_picture_name, (u8 *)NBG0_MEMORY, 143360);
    vdp2_map_picture(20, 14, ending_save_picture_name, ending_picture_layer);
    UNDECLARED(fade_in_and_wait)();
    for (i = 0; i < 100; i++)
        frame_change_wait();
    if (usable_save_count && UNDECLARED(save_write)(current_save_slot)) {
        UNDECLARED(save_check_after_failure)();
        UNDECLARED(save_show_failed_message)();
    }
    for (i = 0; i < 150; i++)
        frame_change_wait();
    UNDECLARED(fade_out_and_wait)();
    UNDECLARED(vdp2_show_nbg1)();
    file_enter_directory(picture_parent_directory);
}
