#include "common.h"
#include "camera.h"
#include "graphics.h"
#include "text.h"
#include "world_map.h"

extern s8 map_path_dot_text[2]; /* a letter used as the dot */

INCLUDE_ASM(main, map_path_dot_text);

void map_path_dot_draw(s16 x, s16 y) {
    /* inside the frame of the map */
    if (x >= 43 && x <= 283 && y >= 46 && y <= 180)
        text_draw(map_path_dot_text, x + 8, y + 3, 2, 11);
}

/* percent of the path is drawn from (x, y) on. The dots are 10 pixels apart. */
void map_path_draw(s16 x, s16 y, s16 x2, s16 y2, s16 percent) {
    x += MAP_LEFT - camera_x;
    x2 += MAP_LEFT - camera_x;
    y += MAP_TOP - camera_y;
    y2 += MAP_TOP - camera_y;
    dotted_line_walk(map_path_dot_draw, x, y, x2, y2, 10, percent);
}
