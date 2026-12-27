#include "common.h"
#include "graphics.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"

void title_screen_show(void) {
    if (menu_background_loaded == 0) {
        UNDECLARED(draw_list_begin)();
        draw_list_end();
        UNDECLARED(vdp2_hide_nbg0)();
        frame_change_wait();
        title_pictures_load();
        UNDECLARED(vdp2_nbg1_show_picture)(320, 224);
        UNDECLARED(vdp2_nbg0_map_title_strip)();
        UNDECLARED(fade_in_and_wait)();
    }
}
